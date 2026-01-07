#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "scene_internal.h"
#include "scene_types.h"
#include "scene_loop.h"
#include "scene_entities.h"
#include "scene_render.h"
#include "lvgl_port.h"

static TaskHandle_t xGameLoopTaskHandle = NULL;

static void game_loop_task(void *pvParameters);
void init_game_loop(){
    xTaskCreatePinnedToCore(game_loop_task, "game_loop", 4096, NULL, 5, &xGameLoopTaskHandle, 1);
}

static void game_loop_task(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    uint32_t last_msec = pdTICKS_TO_MS(xLastWakeTime);

    while (1) {
        uint32_t current_msec = pdTICKS_TO_MS(xTaskGetTickCount());
        uint32_t dt = current_msec - last_msec;
        last_msec = current_msec;

        update_entities(dt);
        if (xSemaphoreTake(lvgl_mux, pdMS_TO_TICKS(10))) {
            if(scene.need_rerun_zorder){
                update_z_order();
                scene.need_rerun_zorder = false;
            }
            entity_update_graphics(&scene.pet, current_msec);
            for (int i = 0; i < scene.entity_count; i++) {
                entity_update_graphics(&scene.entities[i], current_msec);
            }
            
            xSemaphoreGive(lvgl_mux);
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(16));
    }
}