#include "test_event_consumer.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "ui";

static void ui_init(void *ctx)
{
    ui_listener_ctx_t *ui = ctx;

    ui->paused = false;
    ui->has_deferred_nfc = false;

    ESP_LOGI(TAG, "UI listener initialized");
}

static void process_nfc(const event_t *event)
{
    ESP_LOGI(TAG, "Processing NFC payload: %s",
             event->data.nfc.text);
}

static void ui_on_event(void *ctx, const event_t *event)
{
    ui_listener_ctx_t *ui = ctx;
    switch (event->type) {
        case EVENT_TYPE_UI_ACTION:
            ESP_LOGI(TAG, "ui target:%d data:%d",
                event->data.ui.target, event->data.ui.value);

            /* ui->paused = !ui->paused;

            ESP_LOGI(TAG, "Pause toggled -> %s",
                    ui->paused ? "PAUSED" : "RUNNING");

            if (!ui->paused && ui->has_deferred_nfc) {
                ESP_LOGI(TAG, "Replaying deferred NFC event");
                process_nfc(&ui->deferred_nfc);
                ui->has_deferred_nfc = false;
            } */
            break;

        case EVENT_TYPE_NFC_FOUND:
            ESP_LOGI(TAG, "Found NFC");
            break;
        case EVENT_TYPE_NFC_REMOVED:
            ESP_LOGI(TAG, "Removed NFC");
            break;
        case EVENT_TYPE_NFC_READ:
            if (ui->paused) {
                ESP_LOGI(TAG, "Deferring NFC (paused)");
                memcpy(&ui->deferred_nfc, event, sizeof(event_t));
                ui->has_deferred_nfc = true;
            } else {
                process_nfc(event);
            }
            break;

        case EVENT_TYPE_BUTTON:
        
            break;
        case EVENT_TYPE_TOUCH:
            
            ESP_LOGI(TAG, "touch x:%d y:%d",
                event->data.touch.x, event->data.touch.y);
            break;

        default:
            break;
    }
}

static void ui_destroy(void *ctx)
{
    ESP_LOGI(TAG, "UI listener destroyed");
}

const event_listener_t *ui_listener_create(ui_listener_ctx_t *ctx)
{
    static event_listener_t listener;

    listener.init     = ui_init;
    listener.on_event = ui_on_event;
    listener.destroy  = ui_destroy;

    listener.filter.events = EVENT_MASK(EVENT_TYPE_NFC_READ)
        | EVENT_MASK(EVENT_TYPE_NFC_FOUND)
        | EVENT_MASK(EVENT_TYPE_NFC_REMOVED)
        | EVENT_MASK(EVENT_TYPE_UI_ACTION)
        | EVENT_MASK(EVENT_TYPE_BUTTON)
        | EVENT_MASK(EVENT_TYPE_TOUCH);

    listener.filter.states = 0;

    listener.ctx = &listener;

    return &listener;
}
