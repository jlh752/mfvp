#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "scene_internal.h"
#include "scene_types.h"
#include "scene_loop.h"
#include "scene_entities.h"
#include "scene_render.h"
#include "lvgl_port.h"
#include "game_state.h"

static TaskHandle_t xGameLoopTaskHandle = NULL;

static void game_loop_task(void *pvParameters);
void init_game_loop(){
    xTaskCreatePinnedToCore(game_loop_task, "game_loop", 4096, NULL, 5, &xGameLoopTaskHandle, 1);
}

static void game_loop_task(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    uint32_t last_msec = pdTICKS_TO_MS(xLastWakeTime);

    while (1) {
        if (scene.scene_state != SCENE_STATE_TRANSITION 
          && (game_state_get() == GAME_STATE_RUNNING || game_state_get() == GAME_STATE_CUTSCENE)) {
            uint32_t current_msec = pdTICKS_TO_MS(xTaskGetTickCount());
            uint32_t dt = current_msec - last_msec;
            last_msec = current_msec;

            update_entities(dt, current_msec);

            if (xSemaphoreTake(lvgl_mux, pdMS_TO_TICKS(10))) {
                
                //respond to changes in the game objects by manipulating the graphics objects
                for (int i = 0; i < MAX_ENTITIES; i++) {
                    game_entity_t *l_slot = &scene.entities[i];
                    ui_slot_t *u_slot = &scene.ui_registry[i];
                    if(l_slot->active){
                        //cleanup old
                        if(u_slot->instance_id != l_slot->instance_id && u_slot->instance_id != 0){
                            lv_obj_del(u_slot->graphics_obj);
                            u_slot->graphics_obj = NULL;

                            if(u_slot->asset_ptr) { 
                                sprite_free(u_slot->asset_ptr);
                                u_slot->asset_ptr = NULL;
                            }
                            u_slot->instance_id = 0;
                        }
                        
                        //new
                        if (l_slot->active && u_slot->graphics_obj == NULL) {
                            create_ui_for_entity(i, l_slot);
                        }else{
                            entity_update_graphics(l_slot, u_slot->graphics_obj, current_msec);
                        }
                    } else{
                        //cleanup removed
                        if (u_slot->graphics_obj != NULL) {
                            lv_obj_del(u_slot->graphics_obj);
                            u_slot->graphics_obj = NULL;

                            if(u_slot->asset_ptr) { 
                                sprite_free(u_slot->asset_ptr);
                                u_slot->asset_ptr = NULL;
                            }
                            u_slot->instance_id = 0;
                        }
                    }
                }

                if(scene.need_rerun_zorder) {
                    update_z_order(); 
                    scene.need_rerun_zorder = false;
                }

                xSemaphoreGive(lvgl_mux);
            }else {
                //wait a bit
                vTaskDelay(pdMS_TO_TICKS(20));
            }
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(16));
    }
}