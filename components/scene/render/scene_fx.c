#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "../include/scene_fx.h"
#include "../include/scene_render.h"
#include "esp_log.h"

#define FX_QUEUE_LENGTH 16

static QueueHandle_t fx_queue;

void scene_fx_queue_init(void)
{
    fx_queue = xQueueCreate(FX_QUEUE_LENGTH, sizeof(fx_msg_t));
}

void scene_fx_enqueue(fx_msg_t *msg)
{
    if (fx_queue == NULL) return;

    if (xQueueSend(fx_queue, msg, 0) != pdPASS) {
        ESP_LOGI("FX", "FX queue full, dropping effect");
    }
}

void scene_fx_process_queue(void)
{
    fx_msg_t msg;

    while (xQueueReceive(fx_queue, &msg, 0) == pdTRUE)
    {
        switch (msg.type)
        {
            case FX_PING:
                play_move_fx(msg.x, msg.y);
                break;
            case FX_INTERACT:
                play_interact_fx(msg.x, msg.y);
                break;
            case FX_THROW:
                start_throw_animation(msg.ui, msg.x, msg.y, msg.ent);
                break;
        }
    }
}