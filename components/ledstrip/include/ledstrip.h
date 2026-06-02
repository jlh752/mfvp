#pragma once

#include "esp_err.h"
#include "neopixel.h"
#include <driver/gpio.h>

typedef enum {
    LED_PRIORITY_LOW = 0,
    LED_PRIORITY_NORMAL,
    LED_PRIORITY_HIGH,
    LED_PRIORITY_CRITICAL,
} led_anim_priority_t;

typedef enum {
    LED_ANIM_NONE = 0,

    LED_ANIM_IDLE_BREATHE,
    LED_ANIM_SUCCESS,
    LED_ANIM_DENIED,
    LED_ANIM_WARNING,
    LED_ANIM_PARTY,
    LED_ANIM_SLEEP,
    LED_ANIM_WAKE,
    LED_ANIM_FIRE,
    LED_ANIM_PLASMA,
    LED_ANIM_SIREN,

    LED_ANIM_COUNT
} led_anim_type_t;

esp_err_t ledstrip_init(gpio_num_t gpio, uint32_t led_count, uint8_t max_bright);
void ledstrip_play(led_anim_type_t anim, uint32_t duration_ms,
    led_anim_priority_t priority, uint32_t anim_id, float speed);
void ledstrip_stop(void);