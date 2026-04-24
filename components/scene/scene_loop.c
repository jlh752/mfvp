#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "scene_internal.h"
#include "scene_types.h"
#include "scene_loop.h"
#include "scene_entities.h"
#include "scene_render.h"
#include "scene_fx.h"
#include "lvgl_port.h"
#include "game_state.h"

static TaskHandle_t xGameLoopTaskHandle = NULL;

static void game_loop_task(void *pvParameters);
void init_game_loop(){
    scene_fx_queue_init();
    xTaskCreatePinnedToCore(game_loop_task, "game_loop", 4096, NULL, 5, &xGameLoopTaskHandle, 1);
}

static void game_loop_task(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    uint32_t last_msec = pdTICKS_TO_MS(xLastWakeTime);

    while (1) {
        if (should_run_graphics_update()) {
            uint32_t current_msec = pdTICKS_TO_MS(xTaskGetTickCount());
            uint32_t dt = current_msec - last_msec;
            last_msec = current_msec;

            update_entities(dt, current_msec);

            if (xSemaphoreTake(lvgl_mux, pdMS_TO_TICKS(16))) {
                scene_render_update(current_msec);
                scene_fx_process_queue();
                update_volume_status();
                xSemaphoreGive(lvgl_mux);
            }else {
                vTaskDelay(pdMS_TO_TICKS(16));
            }
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(16));
    }
}