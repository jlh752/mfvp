#pragma once

#include "stdbool.h"
#include "esp_err.h"
#include "esp_lcd_touch_xpt2046.h"
#include "driver/spi_common.h"
#include "event_bus.h"
#include <driver/gpio.h>

typedef struct {
    gpio_num_t cs_gpio;
    gpio_num_t irq_gpio;
    spi_host_device_t host_id;
} touch_cfg_t;

esp_err_t touch_init(touch_cfg_t* cfg);
bool touch_read(touch_event_t *point, bool allow_event);
esp_lcd_touch_handle_t touch_get_handle(void);
