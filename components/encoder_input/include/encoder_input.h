#pragma once

#include "driver/gpio.h"

typedef enum {
    ENCODER_TYPE_A,
    ENCODER_TYPE_B,
    ENCODER_TYPE_C
} encoder_type_t;

void encoder_input_init(void);
void encoder_input_add(gpio_num_t gpio_pin_a, gpio_num_t gpio_pin_b, encoder_type_t type);