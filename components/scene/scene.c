#include "scene.h"
#include "datafiles.h"
#include "scene_file.h"
#include "game_state.h"
#include "manifest_file.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "lvgl.h"
#include "sprite_manager.h"
#include "event_bus.h"
#include <string.h>
#include "esp_heap_caps.h"

#define MANIFEST_PATH "S:/manifest.cbor"
#define TRANSITION_TIME_MS 500
#define DISPLAY_HOR_RES 480
#define DISPLAY_VER_RES 320

static const char *TAG = "scene";
static scene_ctx_t scene;
static TaskHandle_t xGameLoopTaskHandle = NULL;

static lv_obj_t* create_layer(lv_obj_t* screen);
static void process_nfc(event_t* event);
static void on_event(void *ctx, const event_t *event);
static const event_listener_t *listener_create();
static void anim_ready_cb(lv_anim_t * a);
static void transition_finished_callback();
static void transition_midway_callback();
static void clear_scene();
static void populate();
static void game_loop_task(void *pvParameters);
static void start_transition_animation(bool fade_out);


//todo store entities that need to process in game loop plus their lvgl objet

esp_err_t init_scene_manager(){
    scene.scene_state = SCENE_STATE_REGULAR;

    if (manifest_load(MANIFEST_PATH, &scene.manifest) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to load manifest");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Loaded manifest %d scenes and %d entities", scene.manifest.scene_count, scene.manifest.entity_count);
    
    lv_obj_t* screen = lv_scr_act();
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);

    scene.bg_layer = create_layer(screen);
    lv_obj_clear_flag(scene.bg_layer, LV_OBJ_FLAG_CLICKABLE);

    scene.bg_canvas = lv_canvas_create(scene.bg_layer);
    lv_obj_set_pos(scene.bg_canvas, 0, 0);

    scene.entities_layer = create_layer(screen);
    scene.game_objects = create_layer(screen);
    scene.fg_layer = create_layer(screen);
    scene.ui_layer = create_layer(screen);
    
    scene.transition_layer = create_layer(screen);
    lv_obj_set_style_bg_color(scene.transition_layer, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scene.transition_layer, 0, 0);

    int8_t current_scene_idx = get_current_scene();
    scene_load(scene.manifest.scenes[current_scene_idx].src, &scene.scene_data);
    populate();

    event_bus_register(listener_create());

    xTaskCreatePinnedToCore(game_loop_task, "game_loop", 4096, NULL, 5, &xGameLoopTaskHandle, 1);

    return ESP_OK;
}

esp_err_t load_scene(int8_t scene_index){
    if(scene.manifest.scene_count >= scene_index){
        return ESP_ERR_NOT_FOUND;
    }

    scene.scene_state = SCENE_STATE_TRANSITION;
    game_state_set(GAME_STATE_CUTSCENE);//disable interactions
    scene.transition_target_scene = scene_index;

    start_transition_animation(true);

    return ESP_OK;
}

static void populate(){
    scene.scene_tiles = sprite_get_asset(scene.scene_data.src_info.tile_src);

    int16_t* tile_count = scene.scene_data.dimensions;
    int8_t* tile_dims = scene.scene_data.src_info.tile_dimensions;

    uint16_t bg_w = tile_count[0] * tile_dims[0];
    uint16_t bg_h = tile_count[1] * tile_dims[1];
    size_t buffer_size = bg_w * bg_h * 3;
    if (scene.bg_canvas_buf == NULL) {
        scene.bg_canvas_buf = heap_caps_malloc(buffer_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }

    lv_canvas_set_buffer(
        scene.bg_canvas,
        scene.bg_canvas_buf,
        bg_w,
        bg_h,
        LV_IMG_CF_TRUE_COLOR_ALPHA
    );
    lv_canvas_fill_bg(scene.bg_canvas, lv_palette_main(LV_PALETTE_GREY), LV_OPA_COVER);

   for (int i = 0; i < scene.scene_data.bg_tile_count; i++) {
        int x = i % tile_count[0];
        int y = i / tile_count[0];
        int tile_idx = scene.scene_data.bg_tiles[i];

        if (tile_idx > 0) {
            canvas_blit_tile(
                scene.bg_canvas,
                scene.scene_tiles,
                tile_dims[0],
                tile_dims[1],
                tile_idx - 1,
                x * tile_dims[0],
                y * tile_dims[1]
            );
        }
    }
    lv_obj_invalidate(scene.bg_canvas);

    for (int i = 0; i < scene.scene_data.fg_tile_count; i++) {
        int x = i % tile_count[0];
        int y = i / tile_count[0];
        int tile_idx = scene.scene_data.fg_tiles[i];
        if (tile_idx > 0) {
            lv_obj_t* t = sprite_create_tile(scene.fg_layer, scene.scene_tiles, 
                tile_dims[0], tile_dims[1], tile_idx - 1);
            lv_obj_set_pos(t, x * tile_dims[0], y * tile_dims[1]);
        }
    }

    for (int i = 0; i < scene.scene_data.entity_count; i++) {
        manifest_entity_t *ent_def = &scene.scene_data.entities[i];
        /*lv_obj_t* ent_obj = */sprite_create_tile(scene.entities_layer, 
            sprite_get_asset(ent_def->src_info.tile_src),
            ent_def->src_info.tile_dimensions[0],
            ent_def->src_info.tile_dimensions[1],
            1
        );
    }

    //todo automatically place the current pet
    //place player at transition entity matching previous scene id, or in the scenes start position if not possible
}

static void clear_scene(){
    lv_obj_clean(scene.bg_layer);
    lv_obj_clean(scene.fg_layer);
    lv_obj_clean(scene.entities_layer);
    
    //todo - logic around what persists in gameobjects layer

    if (scene.scene_tiles) {
        sprite_free(scene.scene_tiles);
        scene.scene_tiles = NULL;
    }
}

static void transition_midway_callback(){
    scene_free(&scene.scene_data);
    scene_load(scene.manifest.scenes[scene.transition_target_scene].src, &scene.scene_data);
    clear_scene();
    populate();
    //todo begin transition from white to normal
}

static void transition_finished_callback(){
    scene.scene_state = SCENE_STATE_REGULAR;
    game_state_set(GAME_STATE_RUNNING);//reenable interactions
}

static lv_obj_t* create_layer(lv_obj_t* screen){
    lv_obj_t* layer = lv_obj_create(screen);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(layer, DISPLAY_HOR_RES, DISPLAY_VER_RES);
    lv_obj_set_style_bg_opa(layer, 0, 0);
    lv_obj_set_style_pad_left(layer, 0 , 0);
    lv_obj_set_style_pad_right(layer, 0 , 0);
    lv_obj_set_style_pad_top(layer, 0 , 0);
    lv_obj_set_style_pad_bottom(layer, 0 , 0);
    lv_obj_set_style_border_width(layer, 0, 0);
    lv_obj_set_style_outline_width(layer, 0, 0);
    return layer;
}

static void process_nfc(event_t* event) {
    uint32_t nfc_id = event->data.ui.value;
    
    for (size_t i = 0; i < scene.manifest.entity_count; i++) {
        if (scene.manifest.entities[i].id == nfc_id) {
            manifest_entity_t *ent = &scene.manifest.entities[i];
            
            lv_obj_t* obj = sprite_create_tile(scene.game_objects, 
                sprite_get_asset(ent->src_info.tile_src),
                ent->src_info.tile_dimensions[0],
                ent->src_info.tile_dimensions[1],
                1);
            lv_obj_set_pos(obj, 100, 100);
            ESP_LOGI(TAG, "Spawned NFC Entity: %s", ent->name);
            break;
        }
    }
}

static void on_event(void *ctx, const event_t *event)
{
    switch (event->type) {
        case EVENT_TYPE_UI_ACTION:
            ESP_LOGI(TAG, "ui target:%d data:%d",
                event->data.ui.target, event->data.ui.value);
            break;
        case EVENT_TYPE_NFC_READ:
            game_state_t game_state = game_state_get();
            if (game_state == GAME_STATE_PAUSED || game_state == GAME_STATE_CUTSCENE || game_state == GAME_STATE_MENU) {
                ESP_LOGI(TAG, "Deferring NFC (paused)");
                memcpy(&scene.deferred_nfc, event, sizeof(event_t));
                scene.has_deferred_nfc = true;
            } else {
                process_nfc(event);
            }
            break;

        case EVENT_TYPE_NFC_REMOVED:
            scene.has_deferred_nfc = false;
            break;
        case EVENT_TYPE_BUTTON:
        
            break;
        case EVENT_TYPE_ENDCUTSCENE://perhaps these can be logically simplified in the events system
        case EVENT_TYPE_CLOSEMENU:
        case EVENT_TYPE_UNPAUSE:
                //process deferred nfc
                if(scene.has_deferred_nfc){
                    ESP_LOGI(TAG, "Replaying deferred NFC event");
                    process_nfc(&scene.deferred_nfc);
                    scene.has_deferred_nfc = false;
                }
            break;
        case EVENT_TYPE_TOUCH:
            ESP_LOGI(TAG, "touch x:%d y:%d",
                event->data.touch.x, event->data.touch.y);
            break;

        default:
            break;
    }
}

static const event_listener_t *listener_create()
{
    static event_listener_t listener;

    listener.on_event = on_event;

    listener.filter.events = EVENT_MASK(EVENT_TYPE_NFC_READ)
        | EVENT_MASK(EVENT_TYPE_NFC_REMOVED)
        | EVENT_MASK(EVENT_TYPE_UI_ACTION)
        | EVENT_MASK(EVENT_TYPE_BUTTON)
        | EVENT_MASK(EVENT_TYPE_TOUCH)
        | EVENT_MASK(EVENT_TYPE_ENDCUTSCENE)
        | EVENT_MASK(EVENT_TYPE_CLOSEMENU)
        | EVENT_MASK(EVENT_TYPE_UNPAUSE);

    listener.filter.states = 0;

    listener.ctx = &listener;

    return &listener;
}

static void start_transition_animation(bool fade_out) {
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, scene.transition_layer);
    lv_anim_set_time(&a, TRANSITION_TIME_MS);
    
    if (fade_out) {
        lv_anim_set_values(&a, 0, 255);
        lv_anim_set_ready_cb(&a, anim_ready_cb); 
    } else {
        lv_anim_set_values(&a, 255, 0);
    }
    
    lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_style_bg_opa);
    lv_anim_start(&a);
}

static void anim_ready_cb(lv_anim_t * a) {
    transition_midway_callback();
    start_transition_animation(false);
    transition_finished_callback();
}

static void game_loop_task(void *pvParameters) {
    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xFrequency = pdMS_TO_TICKS(16);

    while (1) {
        //todo entity main loop
        vTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}