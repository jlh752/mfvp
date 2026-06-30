#include "ledstrip.h"
#include "neopixel.h"
#include "esp_log.h"
#include "esp_check.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "event_bus.h"

static const char *TAG = "ledstrip";

typedef struct {
    led_anim_type_t anim;
    led_anim_priority_t priority;
    uint32_t duration_ms;
    uint32_t elapsed_ms;
    uint32_t anim_id;
    float speed;
    bool active;
} led_anim_state_t;

static tNeopixelContext neopixel;
static led_anim_state_t state;
static uint32_t led_count = 0;
static uint8_t max_brightness = 255;

static void ledstrip_task(void);
static void set_pixel_rgb(int index, uint8_t r, uint8_t g, uint8_t b);
static void set_all_rgb(uint8_t r, uint8_t g, uint8_t b);
static void set_pixel_hsv(int index, uint16_t h, uint8_t s, uint8_t v);

static void anim_spinner(uint32_t t, uint32_t d, uint16_t hue, uint32_t trail_length, uint32_t loops, uint8_t max_val);
static uint32_t calc_n(uint32_t t, uint32_t d, uint32_t loops);

static void anim_idle_breathe(uint32_t t, uint32_t d);
static void anim_success(uint32_t t, uint32_t d);
static void anim_denied(uint32_t t, uint32_t d);
static void anim_warning(uint32_t t, uint32_t d);
static void anim_party(uint32_t t, uint32_t d);
static void anim_sleep(uint32_t t, uint32_t d);
static void anim_wake(uint32_t t, uint32_t d);
static void anim_fire(uint32_t t, uint32_t d);
static void anim_plasma(uint32_t t, uint32_t d);
static void anim_siren(uint32_t t, uint32_t d);

esp_err_t ledstrip_init(gpio_num_t gpio, uint32_t led_cnt, uint8_t max_bright)
{
    led_count = led_cnt;
    max_brightness = max_bright;
    neopixel = neopixel_Init(led_count, gpio);
    memset(&state, 0, sizeof(state));
    xTaskCreate((TaskFunction_t)ledstrip_task, "ledstrip", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "Ledstrip initialized with max brightness: %d", max_brightness);
    ledstrip_stop();
    return ESP_OK;
}

void ledstrip_play(led_anim_type_t anim, uint32_t duration_ms,
    led_anim_priority_t priority, uint32_t anim_id, float speed){
    if (state.active && state.priority > priority) {
        return;
    }
    if(speed == 0)
        speed = 1;
    if(duration_ms == 0)
        duration_ms = 2000;

    state = (led_anim_state_t){
        .anim = anim,
        .priority = priority,
        .duration_ms = duration_ms,
        .elapsed_ms = 0,
        .anim_id = anim_id,
        .speed = speed,
        .active = true
    };
}
void ledstrip_stop(void){
    state.active = false;
    set_all_rgb(0,0,0);
}

static void on_event(void *ctx, const event_t *event){
    switch (event->type) {
        case EVENT_TYPE_LED:
        ledstrip_play(event->data.led.anim, event->data.led.duration_ms,
            event->data.led.priority, event->data.led.anim_id, event->data.led.speed);
            break;
        default:
            break;
    }
}
const event_listener_t* led_listener_create(){
    static event_listener_t listener;
    listener.on_event = on_event;
    listener.filter.events = EVENT_MASK(EVENT_TYPE_LED);
    listener.filter.states = 0;
    listener.ctx = &listener;
    return &listener;
}

//need to handle time carefully to keep it in sync
static void ledstrip_task(void){
    event_bus_register(led_listener_create());

    int64_t last_time = esp_timer_get_time();
    uint32_t taskDelay = 4;
    while (1) {
        if (!state.active) {
            vTaskDelay(30);
            last_time = esp_timer_get_time();
            continue;
        }

        int64_t now = esp_timer_get_time();
        uint32_t delta_ms = (uint32_t)((now - last_time) / 1000);
        if (delta_ms > 0) {
            state.elapsed_ms += delta_ms;
            last_time = now;

            uint32_t t = state.elapsed_ms;
            uint32_t d = state.duration_ms;
            if (t >= d) {
                if (state.anim == LED_ANIM_IDLE_BREATHE) {
                    state.elapsed_ms = 0;
                } else {
                    ledstrip_stop();
                    continue;
                }
            }

            uint32_t virtual_t = (uint32_t)(state.elapsed_ms * state.speed);
            switch (state.anim) {
                case LED_ANIM_IDLE_BREATHE: anim_idle_breathe(virtual_t, d); break;
                case LED_ANIM_SUCCESS: anim_success(virtual_t, d); break;
                case LED_ANIM_DENIED: anim_denied(virtual_t, d); break;
                case LED_ANIM_WARNING: anim_warning(virtual_t, d); break;
                case LED_ANIM_PARTY: anim_party(virtual_t, d); break;
                case LED_ANIM_SLEEP: anim_sleep(virtual_t, d); break;
                case LED_ANIM_WAKE: anim_wake(virtual_t, d); break;
                case LED_ANIM_FIRE: anim_fire(virtual_t, d); break;
                case LED_ANIM_PLASMA: anim_plasma(virtual_t, d); break;
                case LED_ANIM_SIREN: anim_siren(virtual_t, d); break;
                default: break;
            }
        }

        vTaskDelay(taskDelay);
    }
}

static void set_pixel_rgb(int index, uint8_t r, uint8_t g, uint8_t b) {
    if (max_brightness < 255) {
        r = (uint16_t)r * max_brightness / 255;
        g = (uint16_t)g * max_brightness / 255;
        b = (uint16_t)b * max_brightness / 255;
    }
    tNeopixel pixel[] = {{ index, NP_RGB(r, g, b) }};
    neopixel_SetPixel(neopixel, pixel, 1);
}

static void set_all_rgb(uint8_t r, uint8_t g, uint8_t b) {
    for (int i = 0; i < led_count; ++i) {
        set_pixel_rgb(i, r, g, b);
    }
}

static void set_pixel_hsv(int index, uint16_t h, uint8_t s, uint8_t v) {
    float fH = h / 60.0f;
    float fS = s / 255.0f;
    float fV = v / 255.0f;
    float c = fV * fS;
    float x = c * (1 - fabsf(fmodf(fH, 2) - 1));
    float m = fV - c;
    float r = 0, g = 0, b = 0;

    if (fH < 1)      { r = c; g = x; }
    else if (fH < 2) { r = x; g = c; }
    else if (fH < 3) { g = c; b = x; }
    else if (fH < 4) { g = x; b = c; }
    else if (fH < 5) { r = x; b = c; }
    else             { r = c; b = x; }

    uint8_t final_r = (uint8_t)((r + m) * 255);
    uint8_t final_g = (uint8_t)((g + m) * 255);
    uint8_t final_b = (uint8_t)((b + m) * 255);

    set_pixel_rgb(index, final_r, final_g, final_b);
}

static void anim_party(uint32_t t, uint32_t d) {
    uint32_t loops = 3;
    uint32_t n = calc_n(t, d, loops);
    uint16_t global_hue = (uint16_t)(((float)(n % led_count) / led_count) * 360.0f);
    anim_spinner(t, d, global_hue, led_count, loops, 255);
}

static void anim_success(uint32_t t, uint32_t d) {
    uint32_t loops = 3;
    uint16_t green_hue = 100;
    uint32_t trail_length = led_count / 2;
    anim_spinner(t, d, green_hue, trail_length, loops, 255);
}

static void anim_spinner(uint32_t t, uint32_t d, uint16_t hue, uint32_t trail_length, uint32_t loops, uint8_t max_val) {
    uint32_t n = calc_n(t, d, loops);
    uint8_t sat = 255;
    for (int i = 0; i < led_count; i++) {
        int distance_behind = ((int)n - i + ((int)loops * led_count)) % led_count;
        if (distance_behind >= 0 && distance_behind < (int)trail_length && i <= (int)n) {
            float fade_factor = 1.0f - ((float)distance_behind / (float)trail_length);
            uint8_t val = (uint8_t)(max_val * fade_factor);
            set_pixel_hsv(i, hue, sat, val);
        } else {
            set_pixel_hsv(i, 0, 0, 0);
        }
    }
}

static uint32_t calc_n(uint32_t t, uint32_t d, uint32_t loops) {
    float progress = (float)t / (float)d;
    if (progress > 1.0f) progress = 1.0f;
    uint32_t total_steps = loops * led_count;
    return (uint32_t)(progress * (float)total_steps);
}

static void anim_idle_breathe(uint32_t t, uint32_t d) {
    float progress = (float)t / d;
    float ebb = (sinf((progress * 2 * M_PI) - (M_PI / 2)) + 1) * 0.5f;
    set_all_rgb(0, 0, (uint8_t)(10 + ebb * 40)); 
}

static void anim_denied(uint32_t t, uint32_t d) {
    bool on = (t / 100) % 2;
    if (on) set_all_rgb(150, 0, 0);
    else set_all_rgb(0, 0, 0);
}

static void anim_warning(uint32_t t, uint32_t d) {
    float progress = (float)t / d;
    uint8_t br = (uint8_t)(50 + sinf(progress * M_PI * 4) * 40);
    set_all_rgb(br, (uint8_t)(br * 0.6f), 0);
}

static void anim_sleep(uint32_t t, uint32_t d) {
    float progress = (float)t / d;
    uint8_t br = (uint8_t)(30 * (1.0f - progress));
    set_all_rgb(br, br / 4, 0);
}

static void anim_wake(uint32_t t, uint32_t d) {
    float progress = (float)t / d;
    uint8_t r = (uint8_t)(progress * 150);
    uint8_t g = (uint8_t)(progress * 80);
    set_all_rgb(r, g, 0);
}

static void anim_fire(uint32_t t, uint32_t d) {
    for (int i = 0; i < led_count; i++) {
        uint8_t flicker = (uint8_t)(rand() % 50);
        uint16_t hue = 0 + (rand() % 20);
        uint8_t sat = 255;
        uint8_t val = 40 + flicker;

        set_pixel_hsv(i, hue, sat, val);
    }
}

static void anim_plasma(uint32_t t, uint32_t d) {
    float time_factor = (float)t / d;
    
    for (int i = 0; i < led_count; i++) {
        float x = (float)i / led_count;
        
        float v1 = sinf(x * 10.0f + time_factor);
        float v2 = sinf(10.0f * (x * sinf(time_factor / 2.0f) + cosf(time_factor / 3.0f)));
        float v3 = sinf(10.0f * (x + time_factor));
        
        float result = (v1 + v2 + v3) / 3.0f;
        uint16_t hue = (uint16_t)(180 + (result * 90)); 
        set_pixel_hsv(i, hue % 360, 255, 20);
    }
}

static void anim_siren(uint32_t t, uint32_t d) {
    int mid = led_count / 2;
    int x = (d - t) / 250 % 2;
    
    for (int i = 0; i < mid; i++) {
        if (x == 0)
            set_pixel_rgb(i, 64, 0, 0);
        else
            set_pixel_rgb(i, 0, 0, 64);
    }

    for (int i = mid; i < led_count; i++) {
        if (x == 0)
            set_pixel_rgb(i, 0, 0, 64);
        else
            set_pixel_rgb(i, 64, 0, 0);
    }
}