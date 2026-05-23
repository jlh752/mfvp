#include "pot_input.h"
#include "event_bus.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define MAX_POTS 2
#define POLL_PERIOD_MS 50
#define TASK_STACK_SIZE 4096
#define TASK_PRIORITY 5
#define CHANGE_THRESHOLD 32

#define MAX_RAW 4095.0

#define ADC_WIDTH ADC_WIDTH_BIT_12
#define ADC_ATTEN ADC_ATTEN_DB_11

#define FILTER_ALPHA 0.2f
#define ADC_DEADZONE 20
#define ADC_SAMPLES 8

static const char *TAG = "pot_input";

typedef struct {
    adc_channel_t channel;
    pot_type_t type;
    uint16_t min_value;
    uint16_t max_value;

    uint16_t last_value;
    uint16_t current_value;

    bool active;
    float filtered_value;
    bool invert;
} pot_t;

static pot_t pots[MAX_POTS];
static int pot_count = 0;

static adc_oneshot_unit_handle_t adc_handle;
static TaskHandle_t pot_task_handle = NULL;

static int read_adc(adc_channel_t channel)
{
    int total = 0;
    int val;

    for (int i = 0; i < ADC_SAMPLES; i++){
        adc_oneshot_read(adc_handle, channel, &val);
        total += val;
    }

    return total / ADC_SAMPLES;
}

void pot_input_add(adc_channel_t channel, pot_type_t type, uint16_t min_value, uint16_t max_value, bool invert)
{
    if (pot_count >= MAX_POTS){
        ESP_LOGE(TAG, "Max pots reached");
        return;
    }

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };

    adc_oneshot_config_channel(adc_handle, channel, &chan_cfg);

    pot_t *pot = &pots[pot_count++];

    pot->channel = channel;
    pot->type = type;
    pot->last_value = 0;
    pot->current_value = 0;
    pot->active = true;
    pot->min_value = min_value;
    pot->max_value = max_value;
    pot->invert = invert;

    ESP_LOGI(TAG, "Added pot type %d on ADC channel %d", type, channel);
}

static uint16_t map_reading(pot_t* pot){
    int16_t val = pot->invert ? MAX_RAW - pot->current_value : pot->current_value;
    return pot->min_value +
       (val * (pot->max_value - pot->min_value)) / MAX_RAW;
}

uint16_t pot_input_get_level(pot_type_t type)
{
    for (int i = 0; i < pot_count; i++){
        if (pots[i].type == type){
            return map_reading(&pots[i]);
        }
    }

    return 0;
}

static void pot_task(void *arg)
{
    ESP_LOGI(TAG, "Potentiometer task started");

    while (1){

        for (int i = 0; i < pot_count; i++){

            pot_t *pot = &pots[i];
            if (!pot->active) continue;

            int raw = read_adc(pot->channel);
            if (raw < ADC_DEADZONE)
                raw = 0;

            if (raw > MAX_RAW - ADC_DEADZONE)
                raw = MAX_RAW;

            pot->filtered_value = (FILTER_ALPHA * raw) +
                      ((1.0f - FILTER_ALPHA) * pot->filtered_value);
            pot->current_value = (uint16_t)pot->filtered_value;

            uint16_t mapped = map_reading(pot);
            if (mapped != pot->last_value){
                pot->last_value = mapped;

                event_t e = {.type = EVENT_TYPE_POT};
                e.data.pot.pot = pot->type;
                e.data.pot.value = mapped;

                event_bus_post(&e);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(POLL_PERIOD_MS));
    }
}

void pot_input_init(adc_unit_t adc)
{
    memset(pots, 0, sizeof(pots));
    pot_count = 0;

    adc_oneshot_unit_init_cfg_t init_cfg = {
        .unit_id = adc,
    };

    adc_oneshot_new_unit(&init_cfg, &adc_handle);

    xTaskCreate(
        pot_task,
        "pot_task",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        &pot_task_handle
    );
}