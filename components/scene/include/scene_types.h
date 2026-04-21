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

typedef struct {
    bool active;
    entity_state_t after_state;
    uint32_t end_time_ms;
    bool can_cancel;
} timed_state_t;

typedef enum {
    TRANSITION_PHASE_NONE,
    TRANSITION_PHASE_PATHING,
    TRANSITION_PHASE_EXITING
} entity_transition_phase_t;

typedef struct {
    bool active;
    entity_transition_phase_t phase;
    entity_event_transition_t def;
    int16_t exit_dir_x;
    int16_t exit_dir_y;
    int32_t init_ms;
} entity_scene_transition_t;

typedef enum {
    HOLD_PHASE_NONE,
    HOLD_PHASE_PATH_TO_TARGET,
    HOLD_PHASE_HELD,
    HOLD_PHASE_DROP
} hold_phase_t;

typedef struct {
    hold_phase_t phase;
    int16_t target_instance_id;
} hold_state_t;

typedef struct {
    uint32_t next_wander_ms;
} wander_state_t;

typedef enum {
    CRAVE_PHASE_NONE,
    CRAVE_PHASE_CRAVING,
    CRAVE_PHASE_COMPLETE,
} crave_phase_t;

typedef struct {
    crave_phase_t phase;
    int16_t wanted_manifest_id; 
    uint32_t next_allowed_ms;
    uint32_t complete_until_ms;
    uint32_t timeout_until_ms;
} craving_state_t;

typedef enum {
    BIN_PHASE_NONE,
    BIN_PHASE_PATH_TO_TARGET
} bin_phase_t;

typedef struct {
    bin_phase_t phase;
    int16_t target_instance_id;
    bool going_in_bin;
} bin_state_t;

typedef struct {
    int32_t next_pickup_check;
    int32_t next_action;
} friend_action_t;

typedef struct game_entity_t game_entity_t; 
typedef struct game_entity_t {
    uint16_t instance_id;
    bool active;

    manifest_entity_t *def;
    float x, y;

    path_data_t path;

    entity_state_t state;
    animation_state_keyframes_t* current_animation;
    int current_frame_idx;
    uint32_t next_frame_ms;
    
    float velocity_x, velocity_y;
    timed_state_t timed_state;

    entity_scene_transition_t scene_transition;

    bool is_held;
    bool was_prev_held;
    game_entity_t* owner;

    bool should_broadcast_spawn;
    
    hold_state_t hold;
    bin_state_t bin;
    craving_state_t craving;
    wander_state_t wander;
    friend_action_t friend_action;
    bool dirty_y;
    bool can_be_cleaned;
} game_entity_t;

typedef struct {
    lv_obj_t* obj;
    int16_t id;
    sprite_asset_t* asset;
} ui_thought_bubble_t;

typedef struct {
    int16_t instance_id;
    lv_obj_t* graphics_obj;
    sprite_asset_t* asset_ptr;
    bool is_animating_pos;
    int current_row;
    ui_thought_bubble_t thought_bubble;
} ui_slot_t;

typedef struct {
    lv_obj_t *obj;
    int16_t start_x;
    int16_t start_y;
    int16_t end_x;
    int16_t end_y;
    game_entity_t* target;
} throw_anim_ctx_t;

typedef struct {
    manifest_data_t manifest;
    scene_definition_t scene_data;
    scene_state_t scene_state;
    int8_t transition_target_scene;
    int8_t current_scene;
    int8_t previous_scene;

    lv_obj_t* bg_layer;
    lv_obj_t* bg_canvas;
    lv_color_t* bg_canvas_buf;
    lv_obj_t* entity_layer_holder;
    size_t entity_layer_count;
    lv_obj_t** entities_layers;
    lv_obj_t* game_objects;//these are not tied to the specific scene, but consists of the player and various things they added via nfc
    lv_obj_t* fg_layer;
    lv_obj_t* ui_layer;
    lv_obj_t* transition_layer;

    int16_t next_instance_id;
    game_entity_t entities[MAX_ENTITIES];
    ui_slot_t ui_registry[MAX_ENTITIES];
    int8_t active_pet;

    sprite_asset_t* scene_tiles;

    bool has_deferred_nfc;
    event_t deferred_nfc;

    int16_t* walkable_indexes;
    int16_t walkable_count;
    bool allow_cravings;

    uint8_t debug_haptic_id;
} scene_ctx_t;