#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

typedef struct {
    int sda_gpio;
    int scl_gpio;
    int irq_gpio;
    int rst_gpio;
    int i2c_port;
} nfc_config_t;

esp_err_t nfc_init(const nfc_config_t *cfg);
bool nfc_get_last_text(char *out, size_t out_len);