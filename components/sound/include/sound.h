#pragma once

#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "event_bus.h"

#define MAX_VOLUME 10

typedef struct {
    gpio_num_t lrc;
    gpio_num_t bclk;
    gpio_num_t din;
    i2s_port_t i2s_port;
} sound_config_t;

esp_err_t audio_init(sound_config_t *cfg);
void audio_register_sound(int16_t id, const char* filename, int8_t max_instances);
void audio_clear_scene_registry();
