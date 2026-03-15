#pragma once

#include <driver/gpio.h>

typedef struct {
    gpio_num_t mosi_gpio;
    gpio_num_t miso_gpio;
    gpio_num_t clock_gpio;
} spi_cfg_t;

void hw_spi_init(spi_cfg_t* cfg);