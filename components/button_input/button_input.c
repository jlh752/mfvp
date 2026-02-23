#include "button_input.h"
#include "event_bus.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "stdbool.h"

#define MAX_BUTTONS 10
#define DEBOUNCE_MS 20
#define POLL_PERIOD_MS 10
#define TASK_STACK_SIZE 4096
#define TASK_PRIORITY 5

static const char *TAG = "button_input";

typedef struct {
    gpio_num_t gpio;
    button_type_t type;

    bool last_raw_state;
    bool stable_state;

    int64_t last_change_time_ms;
    bool active;
} button_t;

static button_t buttons[MAX_BUTTONS];
static int button_count = 0;

static TaskHandle_t button_task_handle = NULL;

static int64_t get_time_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void configure_gpio(gpio_num_t gpio)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << gpio,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    gpio_config(&io_conf);
}

void button_input_add(gpio_num_t gpio_pin, button_type_t type)
{
    if (button_count >= MAX_BUTTONS){
        ESP_LOGE(TAG, "Max buttons reached");
        return;
    }

    configure_gpio(gpio_pin);

    button_t *btn = &buttons[button_count++];

    btn->gpio = gpio_pin;
    btn->type = type;
    btn->last_raw_state = false;
    btn->stable_state = false;
    btn->last_change_time_ms = 0;
    btn->active = true;

    ESP_LOGI(TAG, "Added button type %d on GPIO %d", type, gpio_pin);
}

bool button_is_down(gpio_num_t gpio_pin)
{
    return gpio_get_level(gpio_pin) == 0;
}

static void button_task(void *arg)
{
    ESP_LOGI(TAG, "Button task started");

    while (1){
        int64_t now = get_time_ms();

        for (int i = 0; i < button_count; i++){

            button_t *btn = &buttons[i];
            if (!btn->active) continue;

            //active LOW
            bool raw_pressed = (gpio_get_level(btn->gpio) == 0);

            if (raw_pressed != btn->last_raw_state){
                btn->last_change_time_ms = now;
                btn->last_raw_state = raw_pressed;
            }

            if ((now - btn->last_change_time_ms) > DEBOUNCE_MS){

                if (btn->stable_state != raw_pressed){

                    btn->stable_state = raw_pressed;

                    event_t e = {.type = EVENT_TYPE_BUTTON};
                    e.data.button.gpio = btn->gpio;
                    e.data.button.button = btn->type;
                    e.data.button.pressed = raw_pressed;
                    event_bus_post(&e);
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(POLL_PERIOD_MS));
    }
}

void button_input_init(void)
{
    memset(buttons, 0, sizeof(buttons));
    button_count = 0;

    xTaskCreate(
        button_task,
        "button_task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        &button_task_handle
    );
}