#pragma once

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include <stdint.h>

typedef enum {
    POT_TYPE_A,
    POT_TYPE_B
} pot_type_t;

void pot_input_init(adc_unit_t adc);
void pot_input_add(adc_channel_t channel, pot_type_t type, uint16_t min_value, uint16_t max_value, bool invert);
uint16_t pot_input_get_level(pot_type_t type);