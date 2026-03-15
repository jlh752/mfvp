#pragma once

#include "driver/i2c_master.h"
#include "driver/gpio.h"

typedef struct {
    gpio_num_t sda_gpio;
    gpio_num_t scl_gpio;
    i2c_port_num_t port;
} i2c_cfg_t;

i2c_master_bus_handle_t hw_i2c_init(i2c_cfg_t* cfg);