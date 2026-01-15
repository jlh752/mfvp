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

static const char *TAG = "scene_loop";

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

            if (xSemaphoreTake(lvgl_mux, pdMS_TO_TICKS(16))) {
                //respond to changes in the game objects by manipulating the graphics objects
                for (int i = 0; i < MAX_ENTITIES; i++) {
                    game_entity_t* ent = &scene.entities[i];
                    ui_slot_t* ent_ui = &scene.ui_registry[i];
                    if(ent->active){
                        //cleanup old
                        if(ent_ui->instance_id != ent->instance_id && ent_ui->instance_id != 0){
                            if(ent_ui->graphics_obj != NULL){
                                lv_obj_del(ent_ui->graphics_obj);
                                ent_ui->graphics_obj = NULL;
                            }

                            if(ent_ui->asset_ptr) { 
                                sprite_free(ent_ui->asset_ptr);
                                ent_ui->asset_ptr = NULL;
                            }
                            ent_ui->instance_id = 0;
                        }
                        
                        //new
                        if (ent->active && ent_ui->graphics_obj == NULL) {
                            create_ui_for_entity(i, ent);
                        }else{
                            entity_update_graphics(ent, ent_ui->graphics_obj, current_msec);
                        }
                    } else{
                        //cleanup removed
                        if (ent_ui->graphics_obj != NULL) {
                            lv_obj_del(ent_ui->graphics_obj);
                            ent_ui->graphics_obj = NULL;

                            if(ent_ui->asset_ptr) { 
                                sprite_free(ent_ui->asset_ptr);
                                ent_ui->asset_ptr = NULL;
                            }
                            ent_ui->instance_id = 0;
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
                vTaskDelay(pdMS_TO_TICKS(16));
            }
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(16));
    }
}