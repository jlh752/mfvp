#pragma once

#include "driver/gpio.h"
#include <stdbool.h>

typedef enum {
    BUTTON_TYPE_A,
    BUTTON_TYPE_B,
    BUTTON_TYPE_C
} button_type_t;

void button_input_init(void);
void button_input_add(gpio_num_t gpio_pin, button_type_t type);
bool button_is_down(gpio_num_t gpio_pin);