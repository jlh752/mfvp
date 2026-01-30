#include "stdint.h"
#include "lvgl.h"
#include "esp_log.h"

#include "../include/scene_entities.h"
#include "../include/scene_internal.h"
#include "../include/scene_pathfinding.h"

#define PLAYER_WAVE_DURATION_MS 2500

static const char *TAG = "scene_interactions";

static void game_bg_touch_cb(lv_event_t *e);
static void entity_do_wave(game_entity_t *pet);

static void process_hold_click(game_entity_t *ent);
static void process_animate_click(game_entity_t *ent);
static void process_transition_click(game_entity_t *ent);
static void process_character_click(game_entity_t *pet);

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

void process_entity_click(const event_t *event)
{
    int16_t instance_id = event->data.ui.target;
    game_entity_t *ent = find_entity(instance_id);
    if (!ent || !ent->def || !ent->def->has_click)
        return;

    if (ent->def->type == ENTITY_TYPE_PET || ent->def->type == ENTITY_TYPE_FRIEND){
        process_character_click(ent);
    }

    const entity_click_t *click = &ent->def->click;
    switch (click->action) {
        case ACTION_ANIMATE:
            process_animate_click(ent);
            break;
        case ACTION_SCENE_TRANSITION: 
            process_transition_click(ent);
            break;
        case ACTION_HOLD:
            process_hold_click(ent);
            break;
        default:
            break;
    }
}

static void process_character_click(game_entity_t *ent){
    switch (ent->hold.phase) {
        case HOLD_PHASE_HELD:
            ent->hold.phase = HOLD_PHASE_DROP;
            ESP_LOGI(TAG, "Character throw initiated");
            break;

        case HOLD_PHASE_NONE:
        default:
            entity_do_wave(ent);
            break;
    }
}

static void entity_do_wave(game_entity_t *ent){
    cancel_entity_path(ent);
    change_entity_state(ent, ENTITY_STATE_WAVE);
    ent->timed_state.active = true;
    ent->timed_state.after_state = ENTITY_STATE_IDLE;
    ent->timed_state.end_time_ms = lv_tick_get() + PLAYER_WAVE_DURATION_MS;
}

static void process_animate_click(game_entity_t *ent){
    const entity_click_t *click = &ent->def->click;
    cancel_entity_path(ent);
    change_entity_state(ent, click->data.animate.state);
    ent->timed_state.active = true;
    ent->timed_state.after_state = click->data.animate.after_state;

    ent->timed_state.end_time_ms = lv_tick_get() + (click->data.animate.duration);
}

static void process_transition_click(game_entity_t *ent){
    game_entity_t* pet = find_pet();
        if(pet == NULL)
            return;
    cancel_entity_path(pet);

    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];

    int16_t target_tile_x = ent->x / tile_w;
    int16_t target_tile_y = ent->y / tile_h;
    if (!find_path(pet, target_tile_x, target_tile_y)) {
        ESP_LOGW(TAG, "No path to scene trigger");
        return;
    }

    //todo other chars?

    pet->scene_transition.active = true;
    pet->scene_transition.phase = TRANSITION_PHASE_PATHING;
    pet->scene_transition.init_ms = 0;
    pet->scene_transition.def.scene_destination = ent->def->click.data.transition.scene_destination;
    pet->scene_transition.def.transition_type = ent->def->click.data.transition.transition_type;
    pet->scene_transition.def.completion_sound = ent->def->click.data.transition.completion_sound;
}

static void process_hold_click(game_entity_t *ent){
    game_entity_t* pet = find_pet();
    if(pet == NULL)
        return;

    if (pet->hold.phase != HOLD_PHASE_NONE)
        return;

    cancel_entity_path(pet);

    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
    int16_t tx = ent->x / tile_w;
    int16_t ty = ent->y / tile_h;

    if (!find_path(pet, tx, ty)) {
        pet->hold.phase = HOLD_PHASE_NONE;
    }else{
        pet->hold.phase = HOLD_PHASE_PATH_TO_TARGET;
        pet->hold.target_instance_id = ent->instance_id;
    }
}