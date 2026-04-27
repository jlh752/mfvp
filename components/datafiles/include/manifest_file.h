#pragma once

#include "esp_err.h"
#include "stdint.h"
#include "stdbool.h"
#include "datafile_values.h"

typedef struct {
    char* tile_src;
    int8_t tile_dimensions[2];
    int8_t tile_count[2];
} src_info_t;

typedef enum {
    ENTITY_STATE_IDLE = 0,
    ENTITY_STATE_HAPPY = 1,
    ENTITY_STATE_WALK_U = 2,
    ENTITY_STATE_WALK_D = 3,
    ENTITY_STATE_WALK_L = 4,
    ENTITY_STATE_WALK_R = 5,
    ENTITY_STATE_WAVE = 6,
    ENTITY_STATE_EAT = 7,
    ENTITY_STATE_PLAY1 = 8,
    ENTITY_STATE_PLAY2 = 9
} entity_state_t;

typedef struct {
    entity_state_t state;
    int8_t animation_speed;//frames per second
    int8_t* frames;
    size_t frame_count;
    int16_t sound;
} animation_state_keyframes_t;

typedef enum {
    ENTITY_TYPE_GENERAL = 0,
    ENTITY_TYPE_PET = 1,
    ENTITY_TYPE_TOY = 2,
    ENTITY_TYPE_FRIEND = 3,
    ENTITY_TYPE_FOOD = 4
} entity_type_t;

typedef enum {
    ANIMATION_NONE,
    ANIMATION_PULSE,
    ANIMATION_SHAKE
} entity_animation_t;

typedef enum {
    ACTION_NONE,
    ACTION_SCENE_TRANSITION,
    ACTION_RUN,
    ACTION_ANIMATE,
    ACTION_HOLD,
    ACTION_BIN,
    ACTION_SOUND,
    ACTION_DOOR
} entity_action_t;

typedef enum {
    TRANSITION_NONE,
    TRANSITION_SLIDE
} transition_type_t;

typedef enum {
    UP,
    RIGHT,
    DOWN,
    LEFT
} direction_t;

typedef struct {
    transition_type_t transition_type;
    int8_t scene_destination;
    int8_t completion_sound;
    direction_t exit_direction;
} entity_event_transition_t;

typedef struct {
    int8_t duration;
} entity_event_run_t;

typedef struct {
    entity_state_t state;
    int16_t duration;
    entity_state_t after_state;
} entity_event_animate_t;

typedef struct {
    
} entity_event_hold_t;

typedef struct {
    bool is_open;
    int8_t closed_state;
    int8_t open_state;
    int16_t close_sound;
    int16_t open_sound;
} entity_event_door_t;

typedef struct {
    entity_action_t action;
    entity_animation_t animation;
    int16_t sound;
    int16_t led;
    union {
        entity_event_transition_t transition;
        entity_event_run_t run;
        entity_event_animate_t animate;
        entity_event_hold_t hold;
        entity_event_door_t door;
    } data;
} entity_click_t;

typedef enum {
    SOUND_NONE = 0,
    SOUND_CALL = 1,
    SOUND_HIT = 2,
    SOUND_WAVE = 3,
    SOUND_THANK = 4,
    SOUND_OK = 5,
    SOUND_NO = 6,
    SOUND_EAT = 7,
    SOUND_HAPPY = 8
} sound_type_t;

typedef struct {
    sound_type_t usage;
    int16_t id;
} entity_sound_t;

typedef struct {
    entity_click_t click;
    src_info_t src_info;
    int16_t id;
    entity_type_t type;
    char* name;
    animation_state_keyframes_t* state_frames;
    size_t state_frame_count;
    int8_t speed;
    int16_t tile_location;
    bool blocking;//blocks pathing
    bool has_click;
    entity_animation_t passive_animation;
    entity_sound_t* sounds;
    size_t sound_count;
} manifest_entity_t;

typedef struct {
    char* name;
    char* src;
} manifest_scene_t;

typedef struct {
    int16_t id;
    char* path;
    int8_t max_instances;
} sound_src_t;

typedef struct {
    //toys, pets, and friends will likely not be animated (or be very basic animations) so can all draw from the same spritesheet src easily
    //there is an option to override and have individual spritesheet inside each entity
    src_info_t friends_src_info;
    src_info_t toys_src_info;
    src_info_t pet_src_info;
    src_info_t food_src_info;
    src_info_t ui_src_info;

    manifest_scene_t* scenes;
    size_t scene_count;

    manifest_entity_t *entities;
    sound_src_t sound_src[MAX_SOUNDS];
    size_t entity_count;
} manifest_data_t;
