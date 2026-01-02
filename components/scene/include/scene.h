#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "datafiles.h"
#include "scene_file.h"
#include "game_state.h"
#include "manifest_file.h"
#include "event_bus.h"
#include "esp_log.h"
#include "lvgl.h"
#include "sprite_manager.h"

typedef enum {
    SCENE_STATE_REGULAR,
    SCENE_STATE_TRANSITION
} scene_state_t;

typedef struct {
    manifest_data_t manifest;
    scene_definition_t scene_data;
    scene_state_t scene_state;
    int8_t transition_target_scene;

    lv_obj_t* bg_layer;
    lv_obj_t* bg_canvas;
    lv_color_t* bg_canvas_buf;
    lv_obj_t* entities_layer;
    lv_obj_t* game_objects;//these are not tied to the specific scene, but consists of the player and various things they added via nfc
    lv_obj_t* fg_layer;
    lv_obj_t* ui_layer;
    lv_obj_t* transition_layer;

    lv_obj_t player;

    sprite_asset_t* scene_tiles;

    bool has_deferred_nfc;
    event_t deferred_nfc;
} scene_ctx_t;

esp_err_t init_scene_manager();
esp_err_t load_scene(int8_t index);