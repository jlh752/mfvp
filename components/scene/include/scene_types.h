#pragma once

#include "scene_file.h"
#include "manifest_file.h"
#include "sprite_manager.h"
#include "event_bus.h"
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

#define MAX_PATH_LENGTH 64
#define MAX_ENTITIES 64
#define PET_ENTITY_ID 0

typedef enum {
    SCENE_STATE_REGULAR,
    SCENE_STATE_TRANSITION
} scene_state_t;

typedef struct {
    int16_t x, y;
} coord_t;

typedef struct {
    coord_t steps[MAX_PATH_LENGTH];
    int16_t count;
    int16_t current_index;
    bool active;
} path_data_t;

typedef struct game_entity_t game_entity_t; 
typedef struct game_entity_t {
    uint32_t instance_id;
    bool active;

    manifest_entity_t *def;
    //lv_obj_t* graphics_obj;
    float x, y;

    path_data_t path;

    entity_state_t state;
    animation_state_keyframes_t* current_animation;
    int current_frame_idx;
    uint32_t next_frame_ms;
    
    float velocity_x, velocity_y;

    bool is_held;
    game_entity_t* owner;
} game_entity_t;

typedef struct {
    lv_obj_t* graphics_obj;
    uint32_t instance_id;
} ui_slot_t;

typedef struct {
    manifest_data_t manifest;
    scene_definition_t scene_data;
    scene_state_t scene_state;
    int8_t transition_target_scene;
    int8_t previous_scene;

    lv_obj_t* bg_layer;
    lv_obj_t* bg_canvas;
    lv_color_t* bg_canvas_buf;
    lv_obj_t* entities_layer;
    lv_obj_t* game_objects;//these are not tied to the specific scene, but consists of the player and various things they added via nfc
    lv_obj_t* fg_layer;
    lv_obj_t* ui_layer;
    lv_obj_t* transition_layer;

    uint32_t next_instance_id;
    game_entity_t entities[MAX_ENTITIES];
    ui_slot_t ui_registry[MAX_ENTITIES];
    //game_entity_t* entities;
    //size_t entity_count;

    //game_entity_t pet;
    int8_t active_pet;

    sprite_asset_t* scene_tiles;

    bool has_deferred_nfc;
    event_t deferred_nfc;

    bool need_rerun_zorder;
} scene_ctx_t;

typedef enum {
    UI_CMD_UPDATE_POS,
    UI_CMD_CHANGE_ANIM,
    UI_CMD_SPAWN_ENTITY,
    UI_CMD_DESTROY_ALL
} ui_cmd_type_t;

typedef struct {
    ui_cmd_type_t type;
    uint32_t entity_instance_id;
    union {
        struct { int16_t x, y; } pos;
        int state;
        // ... other data
    } data;
} ui_command_t;