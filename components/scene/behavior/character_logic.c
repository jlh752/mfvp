#include "stdint.h"
#include "math.h"
#include "esp_log.h"
#include "esp_random.h"

#include "datafiles.h"
#include "event_bus.h"
#include "../include/scene_fx.h"
#include "../include/scene_types.h"
#include "../include/scene_internal.h"
#include "../include/scene_entities.h"
#include "../include/scene_render.h"
#include "../include/scene_pathfinding.h"

#define PLAYER_TRANSITION_TIMEOUT 2000
#define WANDER_MIN_PAUSE 1500
#define WANDER_MAX_PAUSE 10000
#define MAX_PATHS_PER_FRAME 1
#define MAX_PICKUPS_PER_FRAME 1

#define EAT_DURATION 3000
#define PET_CRAVE_MIN_DELAY_MS 15000
#define PET_CRAVE_MAX_DELAY_MS 40000
#define PET_CRAVE_COMPLETE_MS 5000
#define PET_CRAVE_TIMEOUT_MS 120000

#define FRIEND_PICKUP_INTERVAL_MS 200
#define FRIEND_PICKUP_DELAY_MS 10000
#define FRIEND_ACTION_MIN_DELAY_MS 10000
#define FRIEND_ACTION_MAX_DELAY_MS 15000
#define FRIEND_PICKUP_RADIUS 1

static void check_scene_transition(game_entity_t *ent);
static void handle_transition_progression(game_entity_t *ent, uint32_t now_ms);
static void handle_hold_progression(game_entity_t *ent, int32_t now_ms);
static void handle_bin_progression(game_entity_t *ent);
static bool drop_held_item(game_entity_t *item, game_entity_t *owner);
static bool start_throw(ui_slot_t *ui, game_entity_t *owner);
static bool eat_held_item(game_entity_t *item, game_entity_t *owner);
static void apply_velocity(game_entity_t* ent, float speed);
static void follow_path(game_entity_t* ent, float speed);
static void update_friend_wander(game_entity_t *ent, uint32_t now_ms, uint8_t* paths_started_this_frame);
static void update_pet_craving(game_entity_t *pet, uint32_t now_ms);
static void update_friend_actions(game_entity_t *ent, uint32_t now_ms, uint8_t* pickups_this_frame);
static uint16_t pick_random_craveable(void);
static void pickup_item(game_entity_t* ent, int16_t instance_id, int32_t now_ms);

void update_character_entity(game_entity_t *ent, uint32_t dt, uint32_t now_ms, uint8_t* paths_started_this_frame, uint8_t* pickups_this_frame) {
    check_scene_transition(ent);

    if(ent->def->type == ENTITY_TYPE_PET){
        update_pet_craving(ent, now_ms);
        handle_transition_progression(ent, now_ms);
    }

    handle_hold_progression(ent, now_ms);
    handle_bin_progression(ent);
    
    if (ent->def->type == ENTITY_TYPE_FRIEND) {
        update_friend_wander(ent, now_ms, paths_started_this_frame);
        update_friend_actions(ent, now_ms, pickups_this_frame);
    }

    float speed = scene.scene_data.src_info.tile_dimensions[0] * (float)ent->def->speed * (dt / 1000.0f);
    if (!ent->path.active){
        apply_velocity(ent, speed);
        return;
    }

    follow_path(ent, speed);
}

static void check_scene_transition(game_entity_t *ent){
    if (!ent->scene_transition.active)
        return;
    if (ent->scene_transition.phase == TRANSITION_PHASE_PATHING && !ent->path.active) {
        if(ent->def->type == ENTITY_TYPE_PET){
            ent->scene_transition.phase = TRANSITION_PHASE_EXITING;
            ent->velocity_x = ent->scene_transition.exit_dir_x * ent->def->speed;
            ent->velocity_y = ent->scene_transition.exit_dir_y * ent->def->speed;
        }
    }
}

static void handle_transition_progression(game_entity_t *ent, uint32_t now_ms){
    if (ent->scene_transition.active){
        if(ent->scene_transition.init_ms == 0)
            ent->scene_transition.init_ms = now_ms;

        uint32_t ms_elapsed_start = now_ms - ent->scene_transition.init_ms;
        if(ent->scene_transition.phase == TRANSITION_PHASE_EXITING
            && (is_entity_offscreen(ent) || ms_elapsed_start > PLAYER_TRANSITION_TIMEOUT)) {
            event_bus_post(&(event_t){
                .type = EVENT_TYPE_SCENE_TRANSITION,
                .data.scene_transition.scene_destination = ent->scene_transition.def.scene_destination,
                .data.scene_transition.transition_type = ent->scene_transition.def.transition_type,
                .data.scene_transition.completion_sound = ent->scene_transition.def.completion_sound
            });
            ent->scene_transition.active = false;
        }
    }
}

static void handle_hold_progression(game_entity_t *ent, int32_t now_ms){
    if (ent->hold.phase == HOLD_PHASE_DROP) {
        game_entity_t *held_ent = find_entity(ent->hold.target_instance_id);
        if(held_ent && held_ent->is_held && held_ent->owner == ent){
            bool success = false;
            if(held_ent->def->type == ENTITY_TYPE_FOOD){
                success = eat_held_item(held_ent, held_ent->owner);
            }else{
                success = drop_held_item(held_ent, held_ent->owner);
            }
            if(success){
                ent->friend_action.next_pickup_check = now_ms + FRIEND_PICKUP_DELAY_MS;
            }
        }
        ent->hold.phase = HOLD_PHASE_NONE;
    }

    if (!ent->path.active && ent->hold.phase == HOLD_PHASE_PATH_TO_TARGET) {
        pickup_item(ent, ent->hold.target_instance_id, now_ms);
    }
}

static void pickup_item(game_entity_t* ent, int16_t instance_id, int32_t now_ms){
    game_entity_t *toy = find_entity(instance_id);
    if (!toy || toy->is_held) {
        ent->hold.phase = HOLD_PHASE_NONE;
        return;
    }

    toy->is_held = true;
    toy->owner = ent;

    ent->hold.phase = HOLD_PHASE_HELD;
    ent->hold.target_instance_id = instance_id;
    ent->friend_action.next_action = now_ms
        + (esp_random() % (FRIEND_ACTION_MAX_DELAY_MS - FRIEND_ACTION_MIN_DELAY_MS));

    if(ent->craving.phase == CRAVE_PHASE_CRAVING
      && toy->def->type == ENTITY_TYPE_TOY
      && toy->def->id == ent->craving.wanted_manifest_id){
        ent->craving.phase = CRAVE_PHASE_COMPLETE;
        ent->craving.complete_until_ms = lv_tick_get() + PET_CRAVE_COMPLETE_MS;
        event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_PARTY, .data.led.duration_ms = 2000, .data.led.priority = LED_PRIORITY_HIGH };
        event_bus_post(&led_ev);
        try_play_sound(ent, SOUND_HAPPY);
        event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 92, .data.haptic.effect2 = 92 };
        event_bus_post(&haptic_ev);
    }
}

static void handle_bin_progression(game_entity_t *ent){
    if (!ent->path.active && ent->bin.phase == BIN_PHASE_PATH_TO_TARGET) {
        game_entity_t* toy = find_entity(ent->hold.target_instance_id);
        if(toy != NULL){
            toy->x = ent->x;
            toy->y = ent->y;
            toy->bin.going_in_bin = true;
            toy->bin.target_instance_id = ent->bin.target_instance_id;
            toy->is_held = NULL;
            toy->owner = NULL;
            ent->hold.phase = HOLD_PHASE_NONE;
            
        }
        ent->bin.phase = BIN_PHASE_NONE;
    }
}

static bool drop_held_item(game_entity_t *item, game_entity_t *owner){
    if (!item || !owner)
        return false;

    ui_slot_t *item_ui = find_entity_ui(item->instance_id);
    if (!item_ui || !item_ui->graphics_obj)
        return false;

    if (item_ui->is_animating_pos)
        return false;

    bool success = start_throw(item_ui, owner);
    if(success){
        item->is_held = false;
        item->owner = NULL;
        item->path.active = false;
    }
    return success;
}

static bool start_throw(ui_slot_t *ui, game_entity_t *owner){
    static int16_t min_radius = 2;
    static int16_t max_radius = 3;

    entity_type_t types[] = { ENTITY_TYPE_FRIEND, ENTITY_TYPE_PET };
    game_entity_t* target = find_entity_near_entity(owner,
        max_radius*scene.scene_data.src_info.tile_dimensions[0],
        types, 2, true);

    int16_t tx = 0, ty = 0;
    if(target == NULL){
        if (!find_nearby_walkable_tile(owner, min_radius, max_radius, &tx, &ty)){
            return false;
        }
    }

    fx_msg_t msg = {
        .type = FX_THROW,
        .x = tx,
        .y = ty,
        .ui = ui,
        .ent = target
    };
    scene_fx_enqueue(&msg);

    return true;
}

static bool eat_held_item(game_entity_t *item, game_entity_t *owner){
    if (!item || !owner)
        return false;

    ui_slot_t *item_ui = find_entity_ui(item->instance_id);
    if (!item_ui || !item_ui->graphics_obj)
        return false;

    if (item_ui->is_animating_pos)
        return false;

    change_entity_state(owner, ENTITY_STATE_EAT);
    owner->timed_state.active = true;
    owner->timed_state.after_state = ENTITY_STATE_IDLE;
    owner->timed_state.can_cancel = false;
    owner->timed_state.end_time_ms = lv_tick_get() + EAT_DURATION;
    owner->path.active = false;

    event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 12 };
    event_bus_post(&haptic_ev);
    event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_FIRE, .data.led.duration_ms = 500 };
    event_bus_post(&led_ev);
    try_play_sound(owner, SOUND_EAT);

    if(owner->craving.phase == CRAVE_PHASE_CRAVING && item->def->id == owner->craving.wanted_manifest_id){
        owner->craving.phase = CRAVE_PHASE_COMPLETE;
        owner->craving.complete_until_ms = lv_tick_get() + PET_CRAVE_COMPLETE_MS;
        event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_PARTY, .data.led.duration_ms = 2000, .data.led.priority = LED_PRIORITY_HIGH };
        event_bus_post(&led_ev);
        try_play_sound(owner, SOUND_HAPPY);
        event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 92, .data.haptic.effect2 = 92 };
        event_bus_post(&haptic_ev);
    }

    item->is_held = false;
    item->active = false;
    reset_entity_for_new_scene(item);
    return true;
}

static void apply_velocity(game_entity_t* ent, float speed){
    if(ent->velocity_x > 0)
        ent->x += speed*ent->velocity_x;

    if(ent->velocity_y > 0){
        ent->y += speed*ent->velocity_y;
        ent->dirty_y = true;
    }
}

static void follow_path(game_entity_t* ent, float speed){
    ent->velocity_x = 0;
    ent->velocity_y = 0;

    coord_t target = ent->path.steps[ent->path.current_index];
    if (target.x > ent->x) change_entity_state(ent, ENTITY_STATE_WALK_R);
    else if (target.x < ent->x) change_entity_state(ent, ENTITY_STATE_WALK_L);
    else if (target.y > ent->y) change_entity_state(ent, ENTITY_STATE_WALK_D);
    else if (target.y < ent->y) change_entity_state(ent, ENTITY_STATE_WALK_U);

    float dx = ent->x - target.x;
    if (dx < speed && dx > -speed)
        ent->x = target.x;
    else ent->x += (target.x > ent->x) ? speed : -speed;

    float dy = ent->y - target.y;
    if (dy < speed && dy > -speed)
        ent->y = target.y;
    else {
        ent->y += (target.y > ent->y) ? speed : -speed;
        ent->dirty_y = true;
    }

    if (ent->x == target.x && ent->y == target.y) {
        ent->path.current_index++;
        if (ent->path.current_index >= ent->path.count) {
            ent->path.current_index = 0;
            ent->path.count = 0;
            ent->path.active = false;
            if(ent->scene_transition.phase == TRANSITION_PHASE_PATHING){
                ent->scene_transition.exit_dir_x = 0;
                ent->scene_transition.exit_dir_y = 0;
                switch(ent->state){
                    case ENTITY_STATE_WALK_D:
                        ent->scene_transition.exit_dir_y = 1;
                        break;
                    case ENTITY_STATE_WALK_U:
                        ent->scene_transition.exit_dir_y = -1;
                        break;
                    case ENTITY_STATE_WALK_R:
                        ent->scene_transition.exit_dir_x = 1;
                        break;
                    case ENTITY_STATE_WALK_L:
                        ent->scene_transition.exit_dir_x = -1;
                        break;
                    default:
                    break;
                }
            }else{
                change_entity_state(ent, ENTITY_STATE_IDLE);
            }
        }
    }
}

static void update_friend_wander(game_entity_t *ent, uint32_t now_ms, uint8_t* paths_started_this_frame){
    if (ent->path.active ||
        ent->scene_transition.active)
        return;

    if (ent->timed_state.active && !ent->timed_state.can_cancel)
        return;

    if (now_ms < ent->wander.next_wander_ms)
        return;

    if (*paths_started_this_frame >= MAX_PATHS_PER_FRAME)
        return;

    ent->wander.next_wander_ms =
        now_ms + WANDER_MIN_PAUSE + (esp_random() % (WANDER_MAX_PAUSE - WANDER_MIN_PAUSE));

    int16_t tx, ty;
    if (!find_nearby_walkable_tile(ent, 2*ent->def->speed, 6*ent->def->speed, &tx, &ty))
        return;

    scene_definition_t *s = &scene.scene_data;

    uint16_t px = tx * s->src_info.tile_dimensions[0];
    uint16_t py = ty * s->src_info.tile_dimensions[1];

    bool success = try_path(ent, px, py, false);
    if(success){
        (*paths_started_this_frame)++;
    }
}

static void update_pet_craving(game_entity_t *pet, uint32_t now_ms){
    if(!scene.allow_cravings){
        if(pet->craving.phase != CRAVE_PHASE_NONE)
            pet->craving.phase = CRAVE_PHASE_NONE;
        return;
    }

    bool complete_done = pet->craving.phase == CRAVE_PHASE_COMPLETE && now_ms >= pet->craving.complete_until_ms;
    bool timeout_done = pet->craving.phase == CRAVE_PHASE_CRAVING && now_ms >= pet->craving.timeout_until_ms;
    if (complete_done || timeout_done) {
        pet->craving.phase = CRAVE_PHASE_NONE;
        pet->craving.next_allowed_ms = now_ms +
            (esp_random() % (PET_CRAVE_MAX_DELAY_MS - PET_CRAVE_MIN_DELAY_MS));
        return;
    }

    if(pet->craving.phase != CRAVE_PHASE_NONE)
        return;

    if (now_ms < pet->craving.next_allowed_ms)
        return;

    uint16_t wanted = pick_random_craveable();
    if (!wanted)
        return;

    pet->craving.phase = CRAVE_PHASE_CRAVING;
    pet->craving.wanted_manifest_id = wanted;
    pet->craving.timeout_until_ms = now_ms + PET_CRAVE_TIMEOUT_MS;
}

static void update_friend_actions(game_entity_t *ent, uint32_t now_ms, uint8_t* pickups_this_frame){
    if (now_ms >= ent->friend_action.next_action && ent->hold.phase == HOLD_PHASE_HELD){
        ent->hold.phase = HOLD_PHASE_DROP;
    }
    
    bool can_pickup = ent->path.active && now_ms >= ent->friend_action.next_pickup_check
        && ent->hold.phase == HOLD_PHASE_NONE;
    if (can_pickup && *pickups_this_frame < MAX_PICKUPS_PER_FRAME){
        entity_type_t types[] = { ENTITY_TYPE_TOY, ENTITY_TYPE_FOOD };
        game_entity_t* target = find_entity_near_entity(ent,
            FRIEND_PICKUP_RADIUS*scene.scene_data.src_info.tile_dimensions[0],
            types, 2, false);
        if(target != NULL && !target->is_held){
            pickup_item(ent, target->instance_id, now_ms);
        }else{
            ent->friend_action.next_pickup_check = now_ms + FRIEND_PICKUP_INTERVAL_MS;
        }
        (*pickups_this_frame)++;
    }
}

static uint16_t pick_random_craveable(void){
    int candidates[16];
    int count = 0;

    for (int i = 0; i < scene.manifest.entity_count; i++) {
        manifest_entity_t *e = &scene.manifest.entities[i];
        if (e->type == ENTITY_TYPE_TOY || e->type == ENTITY_TYPE_FOOD) {
            candidates[count++] = e->id;
        }
    }

    if (count == 0) return 0;
    return candidates[esp_random() % count];
}