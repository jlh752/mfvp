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
static void tile_to_xy(int16_t index, int16_t* x, int16_t* y);
static void entity_update_graphics(game_entity_t* ent, uint32_t current_msec);
static void entity_change_state(game_entity_t* entity, entity_state_t state);
static void update_pet(game_entity_t *pet, uint32_t dt);
static void update_toy(game_entity_t *toy, uint32_t dt);
static void update_friend(game_entity_t *friend, uint32_t dt);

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
    scene.bg_canvas = lv_canvas_create(scene.bg_layer);
    lv_obj_set_pos(scene.bg_canvas, 0, 0);

    scene.entities_layer = create_layer(screen);
    scene.game_objects = create_layer(screen);
    scene.fg_layer = create_layer(screen);
    scene.ui_layer = create_layer(screen);
    
    scene.transition_layer = create_layer(screen);
    lv_obj_set_style_bg_color(scene.transition_layer, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scene.transition_layer, 0, 0);

    scene.active_pet = INVALID_ID;
    for(size_t i = 0; i < scene.manifest.entity_count; i++){
        if(scene.manifest.entities[i].type == ENTITY_TYPE_PET){
            manifest_entity_t* ent = &scene.manifest.entities[i];
            scene.active_pet = ent->id;
            lv_obj_t* ent_obj = sprite_create_tile(scene.entities_layer, 
                sprite_get_asset(ent->src_info.tile_src),
                ent->src_info.tile_dimensions[0],
                ent->src_info.tile_dimensions[1],
                1
            );
            scene.pet.graphics_obj = ent_obj;
            scene.pet.def = ent;
            if(ent->state_frame_count > 0)
                scene.pet.current_animation = &ent->state_frames[0];
            break;
        }
    }
    if(scene.active_pet == INVALID_ID){
        ESP_LOGE(TAG, "At least one pet in manifest is required");
        return ESP_FAIL;
    }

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

    if(scene.previous_scene != INVALID_ID){
        bool found_transition = false;
        for(size_t i = 0; i < scene.scene_data.entity_count; i++){
            manifest_entity_t* ent = &scene.scene_data.entities[i];
            if(ent->has_click && ent->click.action == ACTION_SCENE_TRANSITION
                && ent->click.data.transition.scene_destination == scene.previous_scene){
                    found_transition = true;
                    int16_t x, y;
                    tile_to_xy(ent->tile_location, &x, &y);
                    scene.pet.x = x;
                    scene.pet.y = y;
                }
        }
        if(!found_transition){
            int16_t x, y;
            tile_to_xy(scene.scene_data.pet_start_index, &x, &y);
            scene.pet.x = x;
            scene.pet.y = y;
        }
    }

    scene.entity_count = scene.scene_data.entity_count;
    scene.entities = heap_caps_malloc(
        sizeof(game_entity_t)*scene.entity_count,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    for (int i = 0; i < scene.scene_data.entity_count; i++) {
        manifest_entity_t *ent_def = &scene.scene_data.entities[i];
        if(ent_def->type != ENTITY_TYPE_PET){//can't spawn in pets via this mechanism
            lv_obj_t* ent_obj = sprite_create_tile(scene.entities_layer, 
                sprite_get_asset(ent_def->src_info.tile_src),
                ent_def->src_info.tile_dimensions[0],
                ent_def->src_info.tile_dimensions[1],
                1
            );
            scene.entities[i].def = ent_def;
            scene.entities[i].graphics_obj = ent_obj;
            if(ent_def->state_frame_count > 0)
                scene.entities[i].current_animation = &ent_def->state_frames[0];
        }
    }
    
}

static void clear_scene(){
    lv_obj_clean(scene.bg_layer);
    lv_obj_clean(scene.fg_layer);
    lv_obj_clean(scene.entities_layer);
    
    free(scene.entities);
    scene.entities = NULL;
    scene.entity_count = 0;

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
}

static void transition_finished_callback(){
    scene.scene_state = SCENE_STATE_REGULAR;
    game_state_set(GAME_STATE_RUNNING);//reenable interactions
}

static lv_obj_t* create_layer(lv_obj_t* screen){
    lv_obj_t* layer = lv_obj_create(screen);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(layer, DISPLAY_HOR_RES, DISPLAY_VER_RES);
    lv_obj_set_style_bg_opa(layer,0,0);
    lv_obj_set_style_pad_left(layer,0,0);
    lv_obj_set_style_pad_right(layer,0,0);
    lv_obj_set_style_pad_top(layer,0,0);
    lv_obj_set_style_pad_bottom(layer,0,0);
    lv_obj_set_style_border_width(layer,0,0);
    lv_obj_set_style_outline_width(layer,0,0);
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
    uint32_t last_msec = pdTICKS_TO_MS(xLastWakeTime);

    while (1) {
        uint32_t current_msec = pdTICKS_TO_MS(xTaskGetTickCount());
        uint32_t dt = current_msec - last_msec;
        last_msec = current_msec;

        update_pet(&scene.pet, dt); 
        for (int i = 0; i < scene.entity_count; i++) {
            game_entity_t *ent = &scene.entities[i];
            
            switch(ent->def->type) {
                case ENTITY_TYPE_TOY: update_toy(ent, dt); break;
                case ENTITY_TYPE_FRIEND: update_friend(ent, dt); break;
                default: break;
            }
        }

        //lv_lock();
        entity_update_graphics(&scene.pet, current_msec);
        for (int i = 0; i < scene.entity_count; i++) {
            entity_update_graphics(&scene.entities[i], current_msec);
        }
        //lv_unlock();

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(16));
    }
}

static void entity_update_graphics(game_entity_t* ent, uint32_t current_msec){
    lv_obj_set_pos(ent->graphics_obj, (int16_t)ent->x, (int16_t)ent->y);
    bool valid_animation = ent->current_animation && ent->current_animation->animation_speed != 0;
    if(valid_animation && ent->next_frame_ms < current_msec){
        void* img_src = lv_img_get_src(ent->graphics_obj);
        ent->current_frame_idx = (ent->current_frame_idx+1) % ent->current_animation->frame_count;
        sprite_set_tile_index(ent->graphics_obj, img_src,
            ent->def->src_info.tile_dimensions[0], ent->def->src_info.tile_dimensions[1],
            ent->current_animation->frames[ent->current_frame_idx] + 1);
        ent->next_frame_ms = current_msec + 1000 / ent->current_animation->animation_speed;
    }
}

static void entity_change_state(game_entity_t* entity, entity_state_t state){
    for(int i = 0; i < entity->def->state_frame_count; i++){
        if(entity->def->state_frames[i].state == state){
            entity->current_animation = &entity->def->state_frames[i];
            entity->current_frame_idx = 0;
            break;
        }
    }
    entity->state = state;
}

static void update_pet(game_entity_t *pet, uint32_t dt) {
    // 1. Random walk logic or path following
    // 2. Check bit-packed walkable_map using (int)pet->x / tile_width
    // 3. Update animation state based on velocity
}

static void update_toy(game_entity_t *toy, uint32_t dt) {
    if (toy->is_held) {
        
    } else if (abs(toy->velocity_x) > 0) {
        
    } else if (abs(toy->velocity_y) > 0) {
        
    }
}

static void update_friend(game_entity_t *friend, uint32_t dt) {
    
}

static void tile_to_xy(int16_t index, int16_t* x, int16_t* y){
    int16_t index_x = index % scene.scene_data.dimensions[0];
    *x = index_x * scene.scene_data.src_info.tile_dimensions[0];
    int16_t current_row = index / scene.scene_data.dimensions[0];
    *y = current_row * scene.scene_data.src_info.tile_dimensions[1];
}