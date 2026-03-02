#pragma once

#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"

typedef struct {
    gpio_num_t lrc;
    gpio_num_t bclk;
    gpio_num_t din;
    i2s_port_t i2s_port;
} sound_config_t;

esp_err_t audio_init(sound_config_t *cfg);
void play_sound(const char *path);
