#include "sound.h"
#include "driver/i2s_std.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include <string.h>
#include <stdio.h>
#include <sys/queue.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "datafile_values.h"

#include "game_state.h"

#define MAX_CACHE_SIZE (4 * 1024 * 1024)
#define MAX_VOICES 4
#define SAMPLE_RATE 11025
#define DMA_BUF_LEN 512
#define MAX_DUPLICATE_INSTANCES 2

#define MAX_VOLUME 3
#define BASE_PATH "/sdcard/sound/"
#define MAX_PATH_LENGTH 256

typedef struct {
    char* filename;
} sound_registry_entry_t;

#define SCENE_ID_OFFSET 1000
static sound_registry_entry_t global_registry[MAX_SOUNDS]; 
static sound_registry_entry_t scene_registry[MAX_SCENE_SOUNDS];

static const char *TAG = "AUDIO_MGR";

typedef struct {
    int8_t volume;
    bool muted;
} sound_ctx_t;

typedef struct audio_node {
    int16_t id;
    int16_t *data;
    uint32_t sample_count;
    uint32_t bytes;
    int playing_count;
    TAILQ_ENTRY(audio_node) entries;
    sound_registry_entry_t* sound;
} audio_node_t;

typedef struct {
    audio_node_t *asset;
    uint32_t cursor;
    bool active;
} mixer_voice_t;

static i2s_chan_handle_t i2s_tx_chan = NULL;
static mixer_voice_t s_voices[MAX_VOICES];
static uint32_t current_cache_usage = 0;
TAILQ_HEAD(cache_header_t, audio_node); 
static struct cache_header_t cache_list = TAILQ_HEAD_INITIALIZER(cache_list);
static sound_ctx_t sound_state;

static bool evict_oldest();
static audio_node_t* get_audio_asset(int16_t sound_id);
static void mixer_task(void *arg);

static void play_sound(int16_t sound_id);
static void adjust_volume(volume_change_t change);

esp_err_t audio_init(sound_config_t* cfg){
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(cfg->i2s_port, I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &i2s_tx_chan, NULL));

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = { .mclk = I2S_GPIO_UNUSED, .bclk = cfg->bclk, .ws = cfg->lrc, .dout = cfg->din }
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(i2s_tx_chan, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(i2s_tx_chan));

    sound_state.muted = muted_get();
    sound_state.volume = volume_get();

    xTaskCreatePinnedToCore(mixer_task, "mixer_task", 4096, NULL, 10, NULL, 1);
    
    ESP_LOGI(TAG, "Audio System Initialized at %dHz", SAMPLE_RATE);
    return ESP_OK;
}

static void play_sound(int16_t sound_id){
    audio_node_t* asset = get_audio_asset(sound_id);
    if(!asset) return;
    if(asset->playing_count >= MAX_DUPLICATE_INSTANCES)
        return;

    for(int i = 0; i < MAX_VOICES; i++){
        if(!s_voices[i].active){
            s_voices[i].asset = asset;
            s_voices[i].cursor = 0;
            asset->playing_count++;
            s_voices[i].active = true;
            return;
        }
    }
}

void audio_register_sound(int16_t id, const char* filename) {
    if(id < SCENE_ID_OFFSET){
        if(id >= MAX_SOUNDS){
            ESP_LOGE(TAG, "ID %d above maximum of %d", id, MAX_SOUNDS);
            return;
        }

        global_registry[id].filename = strdup(filename);
    }else{
        if(id >= MAX_SCENE_SOUNDS){
            ESP_LOGE(TAG, "ID %d above maximum of %d for scene", id, MAX_SOUNDS);
            return;
        }
        
        scene_registry[id - SCENE_ID_OFFSET].filename = strdup(filename);
    }
}

static void audio_clear_scene_registry(){
    ESP_LOGI(TAG, "Cleaning up audio for scene transition...");

    for (int i = 0; i < MAX_SCENE_SOUNDS; i++) {
        if (scene_registry[i].filename) {
            free(scene_registry[i].filename);
            scene_registry[i].filename = NULL;
        }
    }

    audio_node_t *item, *tmp;
    TAILQ_FOREACH_SAFE(item, &cache_list, entries, tmp) {
        if (item->id >= SCENE_ID_OFFSET && item->playing_count == 0) {
            ESP_LOGD(TAG, "Evicting scene asset ID: %d", item->id);
            
            current_cache_usage -= item->bytes;
            TAILQ_REMOVE(&cache_list, item, entries);
            
            if (item->data) {
                heap_caps_free(item->data);
            }
            free(item);
        }
    }
    
    ESP_LOGI(TAG, "Audio cleanup complete. Cache usage: %u bytes", (unsigned int)current_cache_usage);
}

static void adjust_volume(volume_change_t change){
    switch(change){
        case VOLUME_INCREASE:
            if(sound_state.volume < MAX_VOLUME)
                sound_state.volume++;
            break;
        case VOLUME_DECREASE:
            if(sound_state.volume > 0)
                sound_state.volume--;
            break;
        case VOLUME_MUTE:
            sound_state.muted = true;
            break;
        case VOLUME_UNMUTE:
            sound_state.muted = false;
            break;
    }
}

static void on_event(void *ctx, const event_t *event)
{
    ESP_LOGI(TAG, "event %d", event->type);
    switch (event->type) {
        case EVENT_TYPE_PLAY_SOUND:
            ESP_LOGI(TAG, "play sound:%d", event->data.sound.sound_id);
            play_sound(event->data.sound.sound_id);
            break;
        case EVENT_TYPE_CHANGE_VOLUME:
            ESP_LOGI(TAG, "volume change %d", event->data.volume);
            adjust_volume(event->data.volume);
            break;
        case EVENT_TYPE_SCENE_TRANSITION:
            audio_clear_scene_registry();
            break;
        default:
            break;
    }
}
const event_listener_t* sound_listener_create()
{
    static event_listener_t listener;

    listener.on_event = on_event;

    listener.filter.events = EVENT_MASK(EVENT_TYPE_PLAY_SOUND)
        | EVENT_MASK(EVENT_TYPE_CHANGE_VOLUME)
        | EVENT_MASK(EVENT_TYPE_SCENE_TRANSITION);

    listener.filter.states = 0;

    listener.ctx = &listener;
    ESP_LOGI(TAG, "Init sound listener");
    return &listener;
}

static void mixer_task(void *arg){
    int16_t mix_buffer[DMA_BUF_LEN];
    size_t bytes_written;

    event_bus_register(sound_listener_create());

    while(1){
        memset(mix_buffer, 0, sizeof(mix_buffer));
        if(!sound_state.muted && sound_state.volume > 0){
            for(int v = 0; v < MAX_VOICES; v++){
                if(!s_voices[v].active)
                    continue;

                audio_node_t *as = s_voices[v].asset;
                for(int i = 0; i < DMA_BUF_LEN; i++){
                    if(s_voices[v].cursor < as->sample_count){
                        //saturated add (fixed point)
                        int32_t mixed = mix_buffer[i] + as->data[s_voices[v].cursor++];
                        if(mixed > 32767)
                            mixed = 32767;
                        else if(mixed < -32768)
                            mixed = -32768;
                        mix_buffer[i] = (int16_t)mixed;
                    }else{
                        s_voices[v].active = false;
                        as->playing_count--;
                        break;
                    }
                }

                for(int i = 0; i < DMA_BUF_LEN; i++){
                    mix_buffer[i] = (mix_buffer[i] * sound_state.volume) / MAX_VOLUME;
                }
            }
        }

        i2s_channel_write(i2s_tx_chan, mix_buffer, sizeof(mix_buffer), &bytes_written, portMAX_DELAY);
    }
}

static audio_node_t* get_audio_asset(int16_t sound_id){
    audio_node_t *item;
    TAILQ_FOREACH(item, &cache_list, entries) {
        if (item->id == sound_id) {
            TAILQ_REMOVE(&cache_list, item, entries);
            TAILQ_INSERT_HEAD(&cache_list, item, entries);
            return item;
        }
    }

    sound_registry_entry_t* entry = NULL;
    if (sound_id < SCENE_ID_OFFSET)
        entry = &global_registry[sound_id];
    else
        entry = &scene_registry[sound_id - SCENE_ID_OFFSET];

    if (!entry->filename)
        return NULL;

    char full_path[MAX_PATH_LENGTH];
    snprintf(full_path, MAX_PATH_LENGTH, "%s%s", BASE_PATH, entry->filename);
        ESP_LOGI(TAG, "open: %s", full_path);
    FILE* f = fopen(full_path, "rb");
    if (!f) {
        ESP_LOGE(TAG, "Failed to open: %s", full_path);
        return NULL;
    }

    char chunk_id[4];
    int32_t chunk_size;
    bool found_data = false;

    fseek(f, 12, SEEK_SET);//riff

    while(fread(chunk_id, 1, 4, f) == 4){
        fread(&chunk_size, 4, 1, f);
        if(memcmp(chunk_id, "data", 4) == 0){
            found_data = true;
            break;
        }
        fseek(f, chunk_size, SEEK_CUR);
    }

    if(!found_data){
        ESP_LOGE(TAG, "No data chunk found in %s", full_path);
        fclose(f);
        return NULL;
    }

    uint32_t data_size = chunk_size;
    while((current_cache_usage + data_size) > MAX_CACHE_SIZE){
        if(!evict_oldest()){
            ESP_LOGE(TAG, "Cache full");
            fclose(f);
            return NULL;
        }
    }

    audio_node_t *new_node = malloc(sizeof(audio_node_t));
    new_node->data = heap_caps_malloc(data_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    
    if(!new_node->data){
        free(new_node);
        fclose(f);
        return NULL;
    }

    fread(new_node->data, 1, data_size, f);
    fclose(f);

    new_node->sample_count = data_size / sizeof(int16_t);
    new_node->bytes = data_size;
    new_node->id = sound_id;
    new_node->playing_count = 0;
    new_node->sound = entry;

    TAILQ_INSERT_HEAD(&cache_list, new_node, entries);
    current_cache_usage += data_size;
    return new_node;
}

static bool evict_oldest(){
    audio_node_t *item;
    TAILQ_FOREACH_REVERSE(item, &cache_list, cache_header_t, entries){
        if(item->playing_count == 0){
            ESP_LOGI(TAG, "Evicting: %d", item->id);
            current_cache_usage -= item->bytes;
            TAILQ_REMOVE(&cache_list, item, entries);
            if(item->data)
                heap_caps_free(item->data);
            free(item);
            return true;
        }
    }
    return false; 
}