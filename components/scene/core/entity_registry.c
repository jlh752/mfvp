#include "stdint.h"
#include "esp_random.h"
#include "esp_log.h"

#include "scene_file.h"
#include "datafiles.h"
#include "../include/scene_internal.h"
#include "../include/scene_entities.h"
#include "../include/scene_pathfinding.h"

static const char *TAG = "scene_entities";

static void update_timed_state(game_entity_t* ent, uint32_t now_ms);

void update_entities(uint32_t dt, uint32_t now_ms){
    uint8_t paths_started_this_frame = 0;
    uint8_t pickup_attempts_this_frame = 0;
    for (int i = 0; i < MAX_ENTITIES; i++) {
        game_entity_t *slot = &scene.entities[i];
        if (!slot->active) continue;
        update_timed_state(slot, now_ms);
        switch(slot->def->type) {
            case ENTITY_TYPE_PET:
            case ENTITY_TYPE_FRIEND:
                update_character_entity(slot, dt, now_ms, &paths_started_this_frame, &pickup_attempts_this_frame); break;
            case ENTITY_TYPE_TOY:
                update_toy_entity(slot, dt, now_ms); break;
            default: break;
        }
    }
}

animation_state_keyframes_t* find_state_keyframes(game_entity_t* entity, entity_state_t state){
    for(int i = 0; i < entity->def->state_frame_count; i++){
        if(entity->def->state_frames[i].state == state){
            return &entity->def->state_frames[i];
            break;
        }
    }
    return NULL;
}

void change_entity_state(game_entity_t* entity, entity_state_t state){
    if(entity->state != state){
        animation_state_keyframes_t* frames = find_state_keyframes(entity, state);
        if(frames){
            entity->current_animation = frames;
            entity->current_frame_idx = 0;
            entity->next_frame_ms = 0;
            if(entity->current_animation->animation_speed == 0)//force update
                entity->current_animation->animation_speed = 1;
        }
        entity->state = state;
        entity->dirty_y = true;
    }
}

int spawn_entity_random(manifest_entity_t* ent_def, bool should_broadcast, bool can_be_cleaned) {
    int16_t x, y;
    int i = 0;
    while(i < scene.walkable_count){
        int walkable_index = scene.walkable_indexes[esp_random() % scene.walkable_count];
        tile_to_xy(walkable_index, &x, &y);
        if(!entity_in_spot(x,y)){
            return spawn_entity(ent_def, x, y, should_broadcast, can_be_cleaned);
        }
        i++;
    }
    return INVALID_ID;
}

bool entity_in_spot(int16_t x, int16_t y){
    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];

    for(int i = 0; i < MAX_ENTITIES; i++){
        if(scene.entities[i].active){
            if(scene.entities[i].x >= x && scene.entities[i].x <= x+tile_w
                && scene.entities[i].y >= y && scene.entities[i].y <= y+tile_h){
                return true;
            }
        }
    }
    return false;
}
game_entity_t* find_entity_near_entity(game_entity_t* ent, int16_t radius, const entity_type_t *types, int type_count, bool empty_hands){
    int32_t radius_sq = (int32_t)(radius * radius);
    for(int i = 0; i < MAX_ENTITIES; i++){
        game_entity_t *e = &scene.entities[i];
        if(e == ent) continue;
        if(!e->active) continue;
        if(empty_hands && e->hold.phase == HOLD_PHASE_HELD) continue;
        
        bool match = false;
        for(int t = 0; t < type_count; t++) {
            if(e->def->type == types[t]) {
                match = true;
                break;
            }
        }

        if(!match) continue;

        int32_t dx = e->x - ent->x;
        int32_t dy = e->y - ent->y;
        if((dx * dx + dy * dy) <= radius_sq) {
            return e;
        }
    }

    return NULL;
}

int spawn_entity(manifest_entity_t* ent_def, int16_t x, int16_t y, bool should_broadcast, bool can_be_cleaned) {
    for (int i = 0; i < MAX_ENTITIES; i++) {
        game_entity_t* ent = &scene.entities[i];
        if (!ent->active) {
            ent->active = true;
            ent->def = ent_def;
            ent->x = (float)x;
            ent->y = (float)y;
            reset_entity_for_new_scene(ent);
            ent->instance_id = ++scene.next_instance_id;//realistically not gonna overflow

            ESP_LOGI(TAG, "Entity %s spawned in slot %d. x: %f y: %f inst: %d. can_Be_cleaned %d", ent_def->name, i, ent->x, ent->y, ent->instance_id, can_be_cleaned ? 1 : 0);

            ent->can_be_cleaned = can_be_cleaned;
            ent->should_broadcast_spawn = should_broadcast;
            if(should_broadcast){
                change_entity_state(ent, ENTITY_STATE_IDLE);
                ent->timed_state.end_time_ms = lv_tick_get() + 10000;
            }

            if(ent->def->has_click && ent->def->click.action == ACTION_DOOR){
                int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
                int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
                int16_t tx = ent->x / tile_w;
                int16_t ty = ent->y / tile_h;

                if(ent->def->click.data.door.is_open){
                    change_entity_state(ent, ent->def->click.data.door.open_state);
                    set_tile_walkable(tx, ty, true);
                }else{
                    change_entity_state(ent, ent->def->click.data.door.closed_state);
                    set_tile_walkable(tx, ty, false);
                }
            }
            
            return i;
        }
    }

    ESP_LOGW(TAG, "Failed to spawn entity: No empty slots available!");
    return -1;
}

game_entity_t* find_entity(int16_t instance_id){
    for (size_t i = 0; i < MAX_ENTITIES; i++) {
        if(scene.entities[i].active)
        if (scene.entities[i].active &&
            scene.entities[i].def &&
            scene.entities[i].instance_id == instance_id) {
            return &scene.entities[i];
            break;
        }
    }
    return NULL;
}

int find_entity_index(int16_t instance_id){
    for (size_t i = 0; i < MAX_ENTITIES; i++) {
        if(scene.entities[i].active)
        if (scene.entities[i].active &&
            scene.entities[i].def &&
            scene.entities[i].instance_id == instance_id) {
            return i;
            break;
        }
    }
    return INVALID_ID;
}

game_entity_t* find_pet(){
    for (size_t i = 0; i < MAX_ENTITIES; i++) {
        if (scene.entities[i].active &&
            scene.entities[i].def &&
            scene.entities[i].def->type == ENTITY_TYPE_PET) {
            return &scene.entities[i];
            break;
        }
    }
    return NULL;
}

bool entity_should_preserve(const game_entity_t* ent){
    if(!ent->active || !ent->def) return false;

    return ent->def->type == ENTITY_TYPE_PET
        || (ent->def->type == ENTITY_TYPE_FRIEND && ent->can_be_cleaned)
        || ent->is_held;
}

void reset_entity_for_new_scene(game_entity_t* ent){
    ent->path.active = false;
    ent->path.count = 0;
    ent->path.current_index = 0;

    ent->velocity_x = 0;
    ent->velocity_y = 0;

    ent->scene_transition.active = false;
    ent->scene_transition.phase = TRANSITION_PHASE_NONE;
    ent->scene_transition.init_ms = 0;

    ent->timed_state.active = false;

    ent->wander.next_wander_ms = 0;

    ent->dirty_y = true;
    ent->should_broadcast_spawn = false;

    ent->bin.going_in_bin = false;
    ent->bin.phase = BIN_PHASE_NONE;

    ent->current_frame_idx = 0;
    ent->next_frame_ms = 0;
    ent->state = ENTITY_STATE_IDLE;
    if(ent->def->state_frame_count > 0)
        ent->current_animation = &ent->def->state_frames[0];

    ent->was_prev_held = false;
    if(!ent->is_held){
        ent->owner = NULL;
    }
}

void destroy_entity_fully(int idx){
    game_entity_t* ent = &scene.entities[idx];
    ui_slot_t* ui = &scene.ui_registry[idx];

    ent->active = false;
    ent->is_held = false;
    ent->owner = NULL;
    ent->def = NULL;
    ent->instance_id = 0;

    ent->craving.phase = CRAVE_PHASE_NONE;
    ent->craving.wanted_manifest_id = 0;
    ent->craving.next_allowed_ms = 0;

    ent->bin.going_in_bin = false;
    ent->bin.phase = BIN_PHASE_NONE;
    ent->bin.target_instance_id = 0;

    ent->can_be_cleaned = false;

    if(ui->graphics_obj){
        lv_obj_del(ui->graphics_obj);
        ui->graphics_obj = NULL;
    }

    if(ui->asset_ptr){
        sprite_free(ui->asset_ptr);
        ui->asset_ptr = NULL;
    }

    ui->instance_id = 0;
    ui->is_animating_pos = false;
    ui->current_row = 0;

    if (ui->thought_bubble.obj) {
        lv_obj_del(ui->thought_bubble.obj);
        ui->thought_bubble.obj = NULL;
    }
    ui->thought_bubble.id = 0;
}

static void update_timed_state(game_entity_t* ent, uint32_t now_ms)
{
    if (!ent->active || !ent->timed_state.active)
        return;

    if (now_ms >= ent->timed_state.end_time_ms) {
        change_entity_state(ent, ent->timed_state.after_state);
        ent->timed_state.active = false;
    }
}