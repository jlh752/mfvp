#include "stdint.h"
#include "math.h"
#include "esp_log.h"

#include "event_bus.h"
#include "../include/scene_types.h"
#include "../include/scene_internal.h"
#include "../include/scene_entities.h"
#include "../include/scene_render.h"

#define PLAYER_TRANSITION_TIMEOUT 2000

static void check_scene_transition(game_entity_t *ent);
static void handle_transition_progression(game_entity_t *ent, uint32_t now_ms);
static void handle_hold_progression(game_entity_t *ent);
static void drop_held_item(game_entity_t *item, game_entity_t *owner);
static void apply_velocity(game_entity_t* ent, float speed);
static void follow_path(game_entity_t* ent, float speed);

void update_character_entity(game_entity_t *ent, uint32_t dt, uint32_t now_ms) {
    check_scene_transition(ent);

    handle_transition_progression(ent, now_ms);

    handle_hold_progression(ent);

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
    if (ent->scene_transition.phase == TRANSITION_PHASE_PATHING &&
        !ent->path.active) {
        ent->scene_transition.phase = TRANSITION_PHASE_EXITING;

        ent->velocity_x = ent->scene_transition.exit_dir_x * ent->def->speed;
        ent->velocity_y = ent->scene_transition.exit_dir_y * ent->def->speed;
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

static void handle_hold_progression(game_entity_t *ent){
    if (ent->hold.phase == HOLD_PHASE_DROP) {
        for (int i = 0; i < MAX_ENTITIES; i++) {
            game_entity_t *held_ent = &scene.entities[i];
            if (held_ent->is_held && held_ent->owner == ent) {
                drop_held_item(held_ent, held_ent->owner);
                break;
            }
        }
        ent->hold.phase = HOLD_PHASE_NONE;
    }

    if (!ent->path.active && ent->hold.phase == HOLD_PHASE_PATH_TO_TARGET) {
        game_entity_t *toy = find_entity(ent->hold.target_instance_id);
        if (!toy || toy->is_held) {
            ent->hold.phase = HOLD_PHASE_NONE;
            return;
        }

        toy->is_held = true;
        toy->owner = ent;

        ent->hold.phase = HOLD_PHASE_HELD;
    }
}

static void drop_held_item(game_entity_t *item, game_entity_t *owner){
    if (!item || !owner)
        return;

    ui_slot_t *item_ui = find_entity_ui(item->instance_id);
    if (!item_ui || !item_ui->graphics_obj)
        return;

    if (item_ui->is_animating_pos)
        return;

    start_throw_animation(item, item_ui, owner);

    item->is_held = false;
    item->owner = NULL;
}

static void apply_velocity(game_entity_t* ent, float speed){
    if(ent->velocity_x > 0)
        ent->x += speed*ent->velocity_x;

    if(ent->velocity_y > 0){
        ent->y += speed*ent->velocity_y;
        scene.need_rerun_zorder = true;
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

    if (fabs(ent->x - target.x) < speed) ent->x = target.x;
    else ent->x += (target.x > ent->x) ? speed : -speed;

    if (fabs(ent->y - target.y) < speed) ent->y = target.y;
    else {ent->y += (target.y > ent->y) ? speed : -speed;scene.need_rerun_zorder = true;}

    if (ent->x == target.x && ent->y == target.y) {
        ent->path.current_index++;
        if (ent->path.current_index >= ent->path.count) {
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