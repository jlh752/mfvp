#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "manifest_file.h"
#include "button_input.h"
#include "encoder_input.h"
#include "ledstrip.h"
#include "pot_input.h"

#define EVENT_MASK(type) ((type) > 0 ? (1ULL << ((type) - 1)) : 0)

typedef enum {
    EVENT_TYPE_INVALID = 0,
    EVENT_TYPE_NFC_FOUND = 1,
    EVENT_TYPE_NFC_REMOVED = 2,
    EVENT_TYPE_NFC_READ = 3,
    EVENT_TYPE_TOUCH = 4,
    EVENT_TYPE_BUTTON = 5,
    EVENT_TYPE_ENCODER = 6,
    EVENT_TYPE_UI_ACTION = 7,
    EVENT_TYPE_PAUSE = 8,
    EVENT_TYPE_UNPAUSE = 9,
    EVENT_TYPE_STARTCUTSCENE = 10,
    EVENT_TYPE_ENDCUTSCENE = 11,
    EVENT_TYPE_OPENMENU = 12,
    EVENT_TYPE_CLOSEMENU = 13,

    EVENT_TYPE_MOVE_REQUEST = 14,
    EVENT_TYPE_MOVE_ACCEPTED = 15,
    EVENT_TYPE_MOVE_REJECTED = 16,
    EVENT_TYPE_ACTION_ACCEPTED = 17,

    EVENT_TYPE_ENTITY_CLICK = 18,
    EVENT_TYPE_SCENE_TRANSITION = 19,
    EVENT_TYPE_SCENE_TRANSITION_CANCEL = 20,
    EVENT_TYPE_SCENE_TRANSITION_MIDWAY = 21,

    EVENT_TYPE_PLAY_SOUND = 22,
    EVENT_TYPE_VOLUME_CHANGE = 23,
    EVENT_TYPE_POT = 24,
    EVENT_TYPE_LED = 25,
    EVENT_TYPE_HAPTIC = 26,

    EVENT_TYPE_SCENE_BOOTED = 27,
} event_type_t;

typedef struct {
    char text[64];
    uint8_t uid[10];
    uint8_t uid_len;
} nfc_read_event_t;

typedef struct {
    uint16_t x;
    uint16_t y;
    bool pressed;
} touch_event_t;

typedef struct {
    uint16_t x;
    uint16_t y;
    uint16_t instance_id;
} move_request_event_t;

typedef struct {
    bool pressed;
    button_type_t button;
} button_event_t;

typedef struct {
    int8_t delta;
    encoder_type_t encoder;
} encoder_event_t;

typedef struct {
    int16_t value;
    pot_type_t pot;
} pot_event_t;

typedef struct {
    uint16_t target;
    uint16_t value;
} ui_event_t;

typedef struct {
    uint16_t sound_id;
} sound_event_t;

typedef struct {
    led_anim_type_t anim;
    uint32_t duration_ms;
    led_anim_priority_t priority;
    uint32_t anim_id;
    uint8_t loops;
    float speed;
} led_event_t;

typedef struct {
    uint8_t effect1;
    uint8_t effect2;
    uint8_t effect3;
    uint8_t effect4;
    uint8_t effect5;
    uint8_t effect6;
    uint8_t effect7;
    uint8_t effect8;
} haptic_event_t;

typedef struct {
    event_type_t type;
    union {
        nfc_read_event_t nfc;
        touch_event_t touch;
        button_event_t button;
        encoder_event_t encoder;
        pot_event_t pot;
        ui_event_t ui;
        move_request_event_t move_request;
        entity_event_transition_t scene_transition;
        sound_event_t sound;
        led_event_t led;
        haptic_event_t haptic;
        int16_t volume;
    } data;
} event_t;

typedef uint64_t event_mask_t;
typedef uint32_t state_mask_t;
typedef struct {
    event_mask_t events;
    state_mask_t states;
} event_filter_t;

typedef struct {
    void (*init)(void *ctx);
    void (*on_event)(void *ctx, const event_t *event);
    void (*destroy)(void *ctx);

    event_filter_t filter;
    void *ctx;
} event_listener_t;

esp_err_t event_bus_init(void);
esp_err_t event_bus_register(const event_listener_t *listener);
esp_err_t event_bus_post(const event_t *event);
esp_err_t event_bus_post_isr(const event_t *event);