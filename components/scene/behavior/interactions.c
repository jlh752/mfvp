#include "stdint.h"
#include "lvgl.h"
#include "esp_log.h"

#include "../include/scene_types.h"
#include "../include/scene_render.h"
#include "../include/scene_entities.h"
#include "../include/scene_internal.h"
#include "../include/scene_pathfinding.h"

#define PLAYER_WAVE_DURATION_MS 2500

static const char *TAG = "scene_interactions";

static void game_bg_touch_cb(lv_event_t *e);
static void entity_do_wave(game_entity_t *pet);

static bool process_hold_click(game_entity_t *ent);
static bool process_bin_click(game_entity_t *ent);
static bool process_animate_click(game_entity_t *ent);
static bool process_transition_click(game_entity_t *ent);
static bool process_character_click(game_entity_t *pet);
static bool process_door_click(game_entity_t *pet);
static void cancel_transition_pathing();
static void cancel_path_wrap(game_entity_t* ent);

void bind_bg_layer_touch(){
    lv_obj_add_event_cb(scene.bg_layer, game_bg_touch_cb, LV_EVENT_RELEASED, NULL);
}

static void game_bg_touch_cb(lv_event_t *e){
    game_entity_t* pet = find_pet();
    if(pet == NULL)
        return;
    lv_point_t p;
    lv_indev_get_point(lv_indev_get_act(), &p);

    event_t ev = {.type = EVENT_TYPE_MOVE_REQUEST};
    ev.data.move_request.x = p.x;
    ev.data.move_request.y = p.y;
    ev.data.move_request.instance_id = pet->instance_id;

    event_bus_post(&ev);
}

bool try_play_sound(game_entity_t* ent, sound_type_t sound){
    if(!ent) return false;
    event_t snd_ev = {.type = EVENT_TYPE_PLAY_SOUND};
    for(int i = 0; i < ent->def->sound_count; i++){
        if(ent->def->sounds[i].usage == sound){
            snd_ev.data.sound.sound_id = ent->def->sounds[i].id;
            event_bus_post(&snd_ev);
            return true;
        }
    }
    return false;
}

bool process_entity_click(const event_t *event){
    int16_t instance_id = event->data.ui.target;
    game_entity_t *ent = find_entity(instance_id);
    if (!ent || !ent->def || !ent->def->has_click)
        return false;
    bool triggered = false;
    if (ent->def->type == ENTITY_TYPE_PET || ent->def->type == ENTITY_TYPE_FRIEND){
        if(process_character_click(ent))
            triggered = true;
    }

    const entity_click_t *click = &ent->def->click;
    switch (click->action) {
        case ACTION_ANIMATE:
            if(process_animate_click(ent))
                triggered = true;
            break;
        case ACTION_SCENE_TRANSITION: 
            if(process_transition_click(ent))
                triggered = true;
            break;
        case ACTION_HOLD:
            if(process_hold_click(ent))
                triggered = true;
            break;
        case ACTION_BIN:
            if(process_bin_click(ent))
                triggered = true;
            break;
        case ACTION_DOOR:
            if(process_door_click(ent))
                triggered = true;
            break;
        default:
            break;
    }

    if(click->sound > 0){
        event_t snd_ev = {.type = EVENT_TYPE_PLAY_SOUND};
        snd_ev.data.sound.sound_id = click->sound;
        event_bus_post(&snd_ev);
    }

    if(triggered){
        int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
        int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
        event_t ev = {.type = EVENT_TYPE_ACTION_ACCEPTED};
        ev.data.move_request.x = ent->x / tile_w;
        ev.data.move_request.y = ent->y / tile_h;
        ev.data.move_request.instance_id = ent->instance_id;
        event_bus_post(&ev);
    }
    return triggered;
}

static bool process_character_click(game_entity_t *ent){
    bool triggered = false;
    switch (ent->hold.phase) {
        case HOLD_PHASE_HELD:
            ent->hold.phase = HOLD_PHASE_DROP;
            triggered = true;
            break;

        case HOLD_PHASE_NONE:
        default:
            entity_do_wave(ent);
            triggered = true;
            break;
    }
    return triggered;
}

static void entity_do_wave(game_entity_t *ent){
    cancel_path_wrap(ent);
    change_entity_state(ent, ENTITY_STATE_WAVE);
    ent->timed_state.active = true;
    ent->timed_state.after_state = ENTITY_STATE_IDLE;
    ent->timed_state.end_time_ms = lv_tick_get() + PLAYER_WAVE_DURATION_MS;
    try_play_sound(ent, SOUND_WAVE);
    event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_FIRE };
    event_bus_post(&led_ev);
    event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 13 };
    event_bus_post(&haptic_ev);
}

static bool process_animate_click(game_entity_t *ent){
    const entity_click_t *click = &ent->def->click;
    cancel_path_wrap(ent);
    change_entity_state(ent, click->data.animate.state);
    ent->timed_state.active = true;
    ent->timed_state.after_state = click->data.animate.after_state;

    ent->timed_state.end_time_ms = lv_tick_get() + (click->data.animate.duration);
    return true;
}

static bool process_transition_click(game_entity_t *ent){
    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];

    int16_t target_tile_x = ent->x / tile_w;
    int16_t target_tile_y = ent->y / tile_h;

    for(int i = 0; i < MAX_ENTITIES; i++){
        game_entity_t* curr_ent = &scene.entities[i];
        if(curr_ent->active
            && (curr_ent->def->type == ENTITY_TYPE_PET || curr_ent->def->type == ENTITY_TYPE_FRIEND)){
            cancel_path_wrap(curr_ent);
            
            if (!find_path(curr_ent, target_tile_x, target_tile_y)) {
                ESP_LOGW(TAG, "No path to scene trigger");
                continue;
            }
            try_play_sound(curr_ent, SOUND_OK);
            event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 10 };
            event_bus_post(&haptic_ev);
            event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_SUCCESS, .data.led.duration_ms = 500 };
            event_bus_post(&led_ev);
            curr_ent->scene_transition.active = true;
            curr_ent->scene_transition.phase = TRANSITION_PHASE_PATHING;
            curr_ent->scene_transition.init_ms = 0;
            curr_ent->scene_transition.def.scene_destination = ent->def->click.data.transition.scene_destination;
            curr_ent->scene_transition.def.transition_type = ent->def->click.data.transition.transition_type;
            curr_ent->scene_transition.def.completion_sound = ent->def->click.data.transition.completion_sound;
            return true;
        }
    }
    try_play_sound(ent, SOUND_NO);
    event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 54 };
    event_bus_post(&haptic_ev);
    event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_DENIED, .data.led.duration_ms = 500 };
    event_bus_post(&led_ev);
    return false;
}

static bool process_hold_click(game_entity_t *ent){
    game_entity_t* pet = find_pet();
    if(pet == NULL)
        return false;

    if (pet->hold.phase != HOLD_PHASE_NONE)
        return false;

    cancel_path_wrap(pet);

    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
    int16_t tx = ent->x / tile_w;
    int16_t ty = ent->y / tile_h;

    if (!find_path(pet, tx, ty)) {
        pet->hold.phase = HOLD_PHASE_NONE;
        try_play_sound(pet, SOUND_NO);
        event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 54 };
        event_bus_post(&haptic_ev);
        event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_DENIED, .data.led.duration_ms = 500 };
        event_bus_post(&led_ev);
    }else{
        pet->hold.phase = HOLD_PHASE_PATH_TO_TARGET;
        pet->hold.target_instance_id = ent->instance_id;
        try_play_sound(pet, SOUND_OK);
        event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 10 };
        event_bus_post(&haptic_ev);
        event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_SUCCESS, .data.led.duration_ms = 500 };
        event_bus_post(&led_ev);
    }
    return true;
}

static bool process_bin_click(game_entity_t *ent){
    game_entity_t* pet = find_pet();
    if(pet == NULL)
        return false;

    if (pet->hold.phase != HOLD_PHASE_HELD){
        try_play_sound(pet, SOUND_NO);
        event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 54 };
        event_bus_post(&haptic_ev);
        event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_DENIED, .data.led.duration_ms = 500 };
        event_bus_post(&led_ev);
        return false;
    }

    cancel_path_wrap(pet);

    int16_t offsets[4][2] = {{1,0}, {-1,0}, {0,1}, {0,-1}};
    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
    int16_t tx = ent->x / tile_w;
    int16_t ty = ent->y / tile_h;
    int16_t x_multiplier = ent->x > pet->x ? -1 : 1;//ensure closest
    int16_t y_multiplier = ent->y > pet->y ? -1 : 1;
    for(int i = 0; i < 4; i++){
        if (find_path(pet, tx + offsets[i][0]*x_multiplier, ty + offsets[i][1]*y_multiplier)) {
            try_play_sound(pet, SOUND_OK);
            event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 10 };
            event_bus_post(&haptic_ev);
            event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_SUCCESS, .data.led.duration_ms = 500 };
            event_bus_post(&led_ev);
            pet->bin.phase = BIN_PHASE_PATH_TO_TARGET;
            pet->bin.target_instance_id = ent->instance_id;
            return true;
        }
    }

    try_play_sound(pet, SOUND_NO);
    event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 54 };
    event_bus_post(&haptic_ev);
    event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_DENIED, .data.led.duration_ms = 500 };
    event_bus_post(&led_ev);
    return false;
}

static bool process_door_click(game_entity_t *ent){
    game_entity_t* pet = find_pet();
    if(pet == NULL)
        return false;

    cancel_path_wrap(pet);

    /*int16_t offsets[4][2] = {{1,0}, {-1,0}, {0,1}, {0,-1}};
    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
    int16_t tx = ent->x / tile_w;
    int16_t ty = ent->y / tile_h;
    int16_t x_multiplier = ent->x > pet->x ? -1 : 1;//ensure closest
    int16_t y_multiplier = ent->y > pet->y ? -1 : 1;
    for(int i = 0; i < 4; i++){
        if (find_path(pet, tx + offsets[i][0]*x_multiplier, ty + offsets[i][1]*y_multiplier)) {
            try_play_sound(pet, SOUND_OK);
            event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 10 };
            event_bus_post(&haptic_ev);
            event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_SUCCESS, .data.led.duration_ms = 500 };
            event_bus_post(&led_ev);
            pet->bin.phase = BIN_PHASE_PATH_TO_TARGET;
            pet->bin.target_instance_id = ent->instance_id;
            return true;
        }
    }

    try_play_sound(pet, SOUND_NO);
    event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 54 };
    event_bus_post(&haptic_ev);
    event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_DENIED, .data.led.duration_ms = 500 };
    event_bus_post(&led_ev);
    return false;*/
    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
    int16_t tx = ent->x / tile_w;
    int16_t ty = ent->y / tile_h;
    if(ent->def->click.data.door.open_state == ent->current_animation->state){
        change_entity_state(ent, ent->def->click.data.door.closed_state);
        set_tile_walkable(tx, ty, false);
    }else{
        change_entity_state(ent, ent->def->click.data.door.open_state);
        set_tile_walkable(tx, ty, true);
    }

    if(ent->def->click.data.door.sound != INVALID_ID){
        event_t snd_ev = {.type = EVENT_TYPE_PLAY_SOUND};
        snd_ev.data.sound.sound_id = ent->def->click.data.door.sound;
        event_bus_post(&snd_ev);
    }

    return true;
}

static void cancel_path_wrap(game_entity_t* ent){
    if(ent->def->type == ENTITY_TYPE_PET && ent->scene_transition.phase == TRANSITION_PHASE_PATHING){
        cancel_transition_pathing();
    }else{
        cancel_entity_path(ent);
    }
}

static void cancel_transition_pathing(){
    for(int i = 0; i < MAX_ENTITIES; i++){
        game_entity_t* curr_ent = &scene.entities[i];
        curr_ent->scene_transition.active = false;
        curr_ent->scene_transition.phase = TRANSITION_PHASE_NONE;
        if(curr_ent->active && curr_ent->scene_transition.phase == TRANSITION_PHASE_PATHING && curr_ent->path.active){
            cancel_entity_path(curr_ent);
        }
    }
}