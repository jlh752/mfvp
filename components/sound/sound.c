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

#include "game_state.h"

#define MAX_CACHE_SIZE (4 * 1024 * 1024)
#define MAX_VOICES 4
#define SAMPLE_RATE 11025
#define DMA_BUF_LEN 512

#define MAX_VOLUME 3
#define BASE_PATH "/sdcard/sound/"

typedef struct {
    int16_t id;
    char* filename;
} sound_registry_entry_t;

#define SCENE_ID_OFFSET 1000
#define MAX_SOUNDS 128
#define MAX_SCENE_SOUNDS 32
static sound_registry_entry_t global_registry[MAX_SOUNDS]; 
static size_t global_registry_size = 0;
static sound_registry_entry_t scene_registry[MAX_SCENE_SOUNDS];
static size_t scene_registry_size = 0;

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
    char* path;
    int playing_count;
    TAILQ_ENTRY(audio_node) entries;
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

static int find_registry_index(sound_registry_entry_t* registry, size_t size, int16_t id) {
    for (int i = 0; i < size; i++) {
        if (registry[i].id == id) return i;
    }
    return -1;
}

void audio_register_sound(int16_t id, const char* filename) {
    sound_registry_entry_t* registry = global_registry;
    size_t* size_ptr = &global_registry_size;
    size_t max_limit = MAX_SOUNDS;

    if (id >= SCENE_ID_OFFSET) {
        registry = scene_registry;
        size_ptr = &scene_registry_size;
        max_limit = MAX_SCENE_SOUNDS;
    }

    if (*size_ptr >= max_limit) {
        ESP_LOGE(TAG, "Registry full for ID %d", id);
        return;
    }

    if (find_registry_index(registry, *size_ptr, id) == -1) {
        registry[*size_ptr].id = id;
        registry[*size_ptr].filename = strdup(filename); 
        (*size_ptr)++; 
        ESP_LOGI(TAG, "Registered sound %d: %s", id, filename);
    }
}

static void audio_clear_scene_registry(){
    ESP_LOGI(TAG, "Cleaning up audio for scene transition...");

    for (int i = 0; i < scene_registry_size; i++) {
        if (scene_registry[i].filename) {
            free(scene_registry[i].filename);
            scene_registry[i].filename = NULL;
        }
    }
    scene_registry_size = 0;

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
    switch (event->type) {
        case EVENT_TYPE_PLAY_SOUND:
            ESP_LOGI(TAG, "play sound:%d", event->data.sound.sound_id);
            break;
        case EVENT_TYPE_CHANGE_VOLUME:
            ESP_LOGI(TAG, "volume change %d", event->data.volume);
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
                        mixed = (mixed * sound_state.volume) / MAX_VOLUME;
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

    const char* filename = NULL;
    if (sound_id < SCENE_ID_OFFSET) {
        int idx = find_registry_index(global_registry, global_registry_size, sound_id);
        if (idx != -1) filename = global_registry[idx].filename;
    } else {
        int idx = find_registry_index(scene_registry, scene_registry_size, sound_id);
        if (idx != -1) filename = scene_registry[idx].filename;
    }

    if (!filename) {
        ESP_LOGE(TAG, "Sound ID %d not found in any registry!", sound_id);
        return NULL;
    }

    char full_path[128];
    int written = snprintf(full_path, sizeof(full_path), "%s%s", BASE_PATH, filename);
    
    if (written >= sizeof(full_path)) {
        ESP_LOGE(TAG, "Path too long: %s", filename);
        return NULL;
    }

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

    strncpy(new_node->path, full_path, sizeof(new_node->path)-1);
    new_node->sample_count = data_size / sizeof(int16_t);
    new_node->bytes = data_size;
    new_node->id = sound_id;
    new_node->playing_count = 0;

    TAILQ_INSERT_HEAD(&cache_list, new_node, entries);
    current_cache_usage += data_size;
    return new_node;
}

static bool evict_oldest(){
    audio_node_t *item;
    TAILQ_FOREACH_REVERSE(item, &cache_list, cache_header_t, entries){
        if(item->playing_count == 0){
            ESP_LOGI(TAG, "Evicting: %s", item->path);
            current_cache_usage -= item->bytes;
            TAILQ_REMOVE(&cache_list, item, entries);
            heap_caps_free(item->data);
            free(item);
            return true;
        }
    }
    return false; 
}