#pragma once

#include <driver/gpio.h>
#include "driver/spi_common.h"

#define LVGL_FS_SD_MOUNT_POINT "/sdcard"

typedef struct {
    gpio_num_t cmd_gpio;
    gpio_num_t clock_gpio;
    gpio_num_t d0_gpio;
} storage_cfg_t;

typedef struct {
    spi_host_device_t host_id;
    gpio_num_t cs_gpio;
} storage_spi_cfg_t;

esp_err_t storage_init(storage_cfg_t* cfg);
esp_err_t storage_spi_init(storage_spi_cfg_t* cfg);