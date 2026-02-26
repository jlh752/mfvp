#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"

typedef struct {
    gpio_num_t sda_gpio;
    gpio_num_t scl_gpio;
    gpio_num_t irq_gpio;
    gpio_num_t rst_gpio;
    i2c_port_num_t i2c_port;
} nfc_config_t;

esp_err_t nfc_init(const nfc_config_t *cfg);
bool nfc_get_last_text(char *out, size_t out_len);