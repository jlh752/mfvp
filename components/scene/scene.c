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

#define MANIFEST_PATH "S:/manifest.cbor"
#define DISPLAY_HOR_RES 320
#define DISPLAY_VER_RES 480

static const char *TAG = "scene";
static scene_ctx_t scene;

//todo store entities that need to process in game loop plus their lvgl objet

static lv_obj_t* create_layer(lv_obj_t* screen){
    lv_obj_t* layer = lv_obj_create(screen);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(layer, DISPLAY_HOR_RES, DISPLAY_VER_RES);
    lv_obj_set_style_bg_opa(layer, 0, 0);
    return layer;
}

void process_nfc(event_t* event){
    //todo locate in manifest, load sprite, and place in gameobjects layer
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

const event_listener_t *listener_create()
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

esp_err_t init_scene_manager(){
    scene.scene_state = SCENE_STATE_REGULAR;

    manifest_load(MANIFEST_PATH, &scene.manifest);
    ESP_LOGE(TAG, "Loaded manifest %d %s", scene.manifest.scene_count, scene.manifest.scenes[0].name);

    int8_t current_scene = get_current_scene();
    load_scene(current_scene);

    lv_obj_t* screen = lv_scr_act();

    //todo compose the various layers into lvgl
    scene.bg_layer = create_layer(screen);
    scene.fg_layer = create_layer(screen);
    //todo entities_layer
    //todo game_objects
    //todo ui layer
    //todo transition_layer

    event_bus_register(listener_create(&scene));

    //todo spawn task to init game loop

    return ESP_OK;
}

void populate(){
    scene.scene_tiles = sprite_get_asset(scene.scene_data.src_info.tile_src);

    //todo use the data in scene object to populate the various layers and entities
    int16_t* tile_count = scene.scene_data.dimensions;
    int8_t* tile_dimensions = scene.scene_data.src_info.tile_dimensions;
    for(int x = 0; x < tile_count[0]; x++) {
        for(int y = 0; y < tile_count[1]; y++) {
            int tile_index = scene.scene_data.bg_tiles[x + y*tile_count[0]];
            if(tile_index != 0){
                lv_obj_t* t = sprite_create_tile(
                    scene.bg_layer,
                    scene.scene_tiles,
                    tile_dimensions[0],
                    tile_dimensions[1],
                    x*y
                );
                lv_obj_set_pos(t, x*tile_dimensions[0], y*tile_dimensions[1]);
            }
        }
    }

    //same for fg

    //entities need special handling i need to work out

    //place player at transition entity matching previous scene id, or in the scenes start position if not possible
}

void clear_scene(){
    //todo clear all children from fb and bg and entities layers

    //clear transient objects from gameobjects layer (e.g. toys don't come to next scene)
    //  todo free sprite data for these objects when unloaded

    //free the scene tile image
    sprite_free(scene.scene_tiles);
}

void transition_midway_callback(){
    scene_free(&scene.scene_data);
    scene_load(scene.manifest.scenes[scene.transition_target_scene].src, &scene.scene_data);
    clear_scene();
    populate();
    //todo begin transition from white to normal
}
void transition_finished_callback(){
    scene.scene_state = SCENE_STATE_REGULAR;
    game_state_set(GAME_STATE_RUNNING);//reenable interactions
}

esp_err_t load_scene(int8_t scene_index){
    if(scene_index == get_current_scene())
        return ESP_OK;
    if(scene.manifest.scene_count >= index){
        return ESP_ERR_NOT_FOUND;
    }
    scene.scene_state = SCENE_STATE_TRANSITION;
    game_state_set(GAME_STATE_CUTSCENE);//disable interactions
    scene.transition_target_scene = scene_index;
    //todo show transition layer and begin animation (fade to white)
    return ESP_OK;
}

