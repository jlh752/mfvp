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

#define MAX_CACHE_SIZE      (4 * 1024 * 1024) // 4MB PSRAM Cap
#define MAX_VOICES          4                 // Simultaneous sounds
#define SAMPLE_RATE         11025             // Your normalized rate
#define DMA_BUF_LEN         512

typedef struct {
    uint8_t ChunkID[4];
    int32_t ChunkSize;
    uint8_t Format[4];
    uint8_t Subchunk1ID[4];
    int32_t Subchunk1Size;
    int16_t AudioFormat;
    int16_t NumChannels;
    int32_t SampleRate;
    int32_t ByteRate;
    int16_t BlockAlign;
    int16_t BitsPerSample;
} wav_header_t;

static const char *TAG = "AUDIO_MGR";

typedef struct audio_node {
    char path[64];
    int16_t *data;
    uint32_t sample_count;
    uint32_t bytes;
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

static bool evict_oldest() {
    audio_node_t *item;
    // Search from tail (oldest) to head for something not in use
    TAILQ_FOREACH_REVERSE(item, &cache_list, cache_header_t, entries) {
        if (item->playing_count == 0) {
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

static audio_node_t* get_audio_asset(const char* path) {
    audio_node_t *item;

            ESP_LOGI(TAG, "trying %s", path);
    // 1. Check Cache
    TAILQ_FOREACH(item, &cache_list, entries) {
        if (strcmp(item->path, path) == 0) {
            ESP_LOGI(TAG, "found %s", item->path);
            TAILQ_REMOVE(&cache_list, item, entries);
            TAILQ_INSERT_HEAD(&cache_list, item, entries);
            return item;
        }
    }

    // 2. Load from SD
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;

    fseek(f, 0, SEEK_END);
    uint32_t data_size = ftell(f) - sizeof(wav_header_t);
    
    while ((current_cache_usage + data_size) > MAX_CACHE_SIZE) {
        if (!evict_oldest()) {
            ESP_LOGE(TAG, "Cache full & locked!");
            fclose(f); return NULL;
        }
    }

    audio_node_t *new_node = malloc(sizeof(audio_node_t));
    new_node->data = heap_caps_malloc(data_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    
    if (!new_node->data) {
        free(new_node); fclose(f); return NULL;
    }

    fseek(f, sizeof(wav_header_t), SEEK_SET);
    fread(new_node->data, 1, data_size, f);
    fclose(f);

    strncpy(new_node->path, path, sizeof(new_node->path)-1);
    new_node->sample_count = data_size / sizeof(int16_t);
    new_node->bytes = data_size;
    new_node->playing_count = 0;

            ESP_LOGI(TAG, "inserting %s", new_node->path);
    TAILQ_INSERT_HEAD(&cache_list, new_node, entries);
    current_cache_usage += data_size;
    return new_node;
}

static void mixer_task(void *arg) {
    int16_t mix_buffer[DMA_BUF_LEN];
    size_t bytes_written;

    while (1) {
        memset(mix_buffer, 0, sizeof(mix_buffer));
        bool active_found = false;

        for (int v = 0; v < MAX_VOICES; v++) {
            if (!s_voices[v].active) continue;
            active_found = true;

            audio_node_t *as = s_voices[v].asset;
            for (int i = 0; i < DMA_BUF_LEN; i++) {
                if (s_voices[v].cursor < as->sample_count) {
                    // Saturated Add (Fixed Point)
                    int32_t mixed = mix_buffer[i] + as->data[s_voices[v].cursor++];
                    if (mixed > 32767) mixed = 32767;
                    else if (mixed < -32768) mixed = -32768;
                    mix_buffer[i] = (int16_t)mixed;
                } else {
                    s_voices[v].active = false;
                    as->playing_count--;
                    break;
                }
            }
        }

        i2s_channel_write(i2s_tx_chan, mix_buffer, sizeof(mix_buffer), &bytes_written, portMAX_DELAY);
        if (!active_found) vTaskDelay(pdMS_TO_TICKS(20));
    }
}


void play_sound(const char* path) {
    audio_node_t* asset = get_audio_asset(path);
    if (!asset) return;

    for (int i = 0; i < MAX_VOICES; i++) {
        if (!s_voices[i].active) {
            s_voices[i].asset = asset;
            s_voices[i].cursor = 0;
            asset->playing_count++;
            s_voices[i].active = true;
            return;
        }
    }
}

esp_err_t audio_init(sound_config_t* cfg){
    // 1. I2S Setup
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(cfg->i2s_port, I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &i2s_tx_chan, NULL));

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = { .mclk = I2S_GPIO_UNUSED, .bclk = cfg->bclk, .ws = cfg->lrc, .dout = cfg->din }
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(i2s_tx_chan, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(i2s_tx_chan));

    // 2. Start Mixer Task
    xTaskCreatePinnedToCore(mixer_task, "mixer_task", 4096, NULL, 10, NULL, 1);
    
    ESP_LOGI(TAG, "Audio System Initialized at %dHz", SAMPLE_RATE);
    return ESP_OK;
}