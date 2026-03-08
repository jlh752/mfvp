#include "event_bus.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_log.h"

#define MAX_LISTENERS 32
#define EVENT_QUEUE_LEN 32

static const char *TAG = "event_bus";

static event_listener_t listeners[MAX_LISTENERS];
static size_t listener_count = 0;

static QueueHandle_t event_queue;
static void event_bus_task(void *arg);

esp_err_t event_bus_init(void)
{
    event_queue = xQueueCreate(EVENT_QUEUE_LEN, sizeof(event_t));
    if (!event_queue)
        return ESP_ERR_NO_MEM;

    xTaskCreate(
        event_bus_task,
        "event_bus",
        4096,
        NULL,
        5,
        NULL);

    return ESP_OK;
}

esp_err_t event_bus_register(const event_listener_t *listener)
{
    if (listener_count >= MAX_LISTENERS)
        return ESP_ERR_NO_MEM;

    listeners[listener_count++] = *listener;

    if (listener->init)
        listener->init(listener->ctx);

    ESP_LOGI(TAG, "Register events=%llu states=%u",
         listener->filter.events,
         listener->filter.states);
    return ESP_OK;
}

esp_err_t event_bus_post(const event_t *event)
{
    if (!event_queue)
        return ESP_ERR_INVALID_STATE;

    return xQueueSend(event_queue, event, 0) == pdTRUE
           ? ESP_OK
           : ESP_ERR_TIMEOUT;
}

esp_err_t event_bus_post_isr(const event_t *event)
{
    if (!event_queue)
        return ESP_ERR_INVALID_STATE;

    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    if (xQueueSendFromISR(event_queue, event,
                          &xHigherPriorityTaskWoken) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    if (xHigherPriorityTaskWoken) {
        portYIELD_FROM_ISR();
    }

    return ESP_OK;
}

static void event_bus_task(void *arg){
    event_t event;
    while (1) {
        if (xQueueReceive(event_queue, &event, portMAX_DELAY)) {
            event_mask_t mask = EVENT_MASK(event.type);
            for (size_t i = 0; i < listener_count; i++){
                ESP_LOGI("EVENT", "%d %d", i, event.type);
                if (listeners[i].filter.events & mask){
                    ESP_LOGI("EVENT", "xx x%d", i);
                    listeners[i].on_event(listeners[i].ctx, &event);
                }
            }
        }
    }
}