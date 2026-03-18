#pragma once

#include "esp_err.h"
#include <esp_lcd_panel_ops.h>
#include <driver/gpio.h>
#include "driver/spi_common.h"

typedef struct {
    gpio_num_t cs_gpio;
    gpio_num_t reset_gpio;
    gpio_num_t dc_gpio;
    spi_host_device_t host_id;
} display_cfg_t;

typedef struct {
    int hor_res;
    int ver_res;
} display_info_t;

esp_err_t display_init(display_cfg_t* cfg);
esp_lcd_panel_handle_t display_get_panel(void);
const display_info_t* display_get_info(void);