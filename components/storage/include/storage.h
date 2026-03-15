#pragma once

#include <driver/gpio.h>

#define LVGL_FS_SD_MOUNT_POINT "/sdcard"

typedef struct {
    gpio_num_t cmd_gpio;
    gpio_num_t clock_gpio;
    gpio_num_t d0_gpio;
} storage_cfg_t;

esp_err_t storage_init(storage_cfg_t* cfg);