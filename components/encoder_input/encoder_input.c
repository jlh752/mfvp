#include "encoder_input.h"
#include "event_bus.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "stdbool.h"

#define MAX_ENCODERS 10
#define POLL_PERIOD_MS 15
#define TASK_STACK_SIZE 4096
#define TASK_PRIORITY 5

static const char *TAG = "encoder_input";

typedef struct {
    gpio_num_t gpio_a;
    gpio_num_t gpio_b;
    encoder_type_t type;
    uint8_t last_state;
    bool active;
} encoder_t;

static uint8_t read_encoder_state(encoder_t *enc);

static encoder_t encoders[MAX_ENCODERS];
static int encoder_count = 0;

static TaskHandle_t encoder_task_handle = NULL;

static void configure_gpio(gpio_num_t gpio){
    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << gpio,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    gpio_config(&io_conf);
}

void encoder_input_add(gpio_num_t gpio_pin_a, gpio_num_t gpio_pin_b, encoder_type_t type){
    if (encoder_count >= MAX_ENCODERS){
        ESP_LOGE(TAG, "Max encoders reached");
        return;
    }

    configure_gpio(gpio_pin_a);
    configure_gpio(gpio_pin_b);

    encoder_t *btn = &encoders[encoder_count++];

    btn->gpio_a = gpio_pin_a;
    btn->gpio_b = gpio_pin_b;
    btn->type = type;
    btn->active = true;

    ESP_LOGI(TAG, "Added encoder type %d on GPIOs %d %d", type, gpio_pin_a, gpio_pin_b);
}

int8_t encoder_get_delta(encoder_t *enc){
    uint8_t state = read_encoder_state(enc);
    int8_t delta = 0;

    if (enc->last_state == 0b11) {
        if (state == 0b01) delta = +1;//cw
        else if (state == 0b10) delta = -1;//acw
    }

    enc->last_state = state;
    return delta;
}

static uint8_t read_encoder_state(encoder_t *enc){
    uint8_t a = gpio_get_level(enc->gpio_a);
    uint8_t b = gpio_get_level(enc->gpio_b);
    return (a << 1) | b;
}

static void encoder_task(void *arg){
    ESP_LOGI(TAG, "Encoder task started");

    while(1){
        for (int i = 0; i < encoder_count; i++){
            encoder_t *btn = &encoders[i];
            if (!btn->active) continue;

            int8_t delta = encoder_get_delta(btn);
            if (delta != 0) {
                event_t e = {
                    .type = EVENT_TYPE_ENCODER,
                    .data.encoder.delta = delta,
                    .data.encoder.encoder = btn->type
                };
                event_bus_post(&e);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_PERIOD_MS));
    }
}

void encoder_input_init(void)
{
    memset(encoders, 0, sizeof(encoders));
    encoder_count = 0;

    xTaskCreate(
        encoder_task,
        "encoder_task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        &encoder_task_handle
    );
}