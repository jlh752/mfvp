#include "stdint.h"
#include "esp_random.h"
#include "esp_log.h"

#include "scene_file.h"
#include "../include/scene_internal.h"
#include "../include/scene_entities.h"

static const char *TAG = "scene_entities";

static void update_timed_state(game_entity_t* ent, uint32_t now_ms);

void update_entities(uint32_t dt, uint32_t now_ms){
    for (int i = 0; i < MAX_ENTITIES; i++) {
        game_entity_t *slot = &scene.entities[i];
        if (!slot->active) continue;
        update_timed_state(slot, now_ms);
        switch(slot->def->type) {
            case ENTITY_TYPE_PET:
            case ENTITY_TYPE_FRIEND:
                update_character_entity(slot, dt, now_ms); break;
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
        }
        entity->state = state;
        scene.need_rerun_zorder = true;
    }
}

int spawn_entity_random(manifest_entity_t* ent_def, bool should_broadcast) {
    int16_t x, y;
    int rand_walkable_index = esp_random() % scene.walkable_count;
    int walkable_index = scene.walkable_indexes[rand_walkable_index];
    tile_to_xy(walkable_index, &x, &y);
    return spawn_entity(ent_def, x, y, should_broadcast);
}

int spawn_entity(manifest_entity_t* ent_def, int16_t x, int16_t y, bool should_broadcast) {
    for (int i = 0; i < MAX_ENTITIES; i++) {
        game_entity_t* ent = &scene.entities[i];
        if (!ent->active) {
            ent->active = true;
            ent->def = ent_def;
            ent->path.active = false;
            ent->x = (float)x;
            ent->y = (float)y;
            ent->velocity_x = 0;
            ent->velocity_y = 0;
            ent->state = ENTITY_STATE_IDLE;
            ent->instance_id = ++scene.next_instance_id;//realistically not gonna overflow

            if(ent_def->state_frame_count > 0)
                ent->current_animation = &ent_def->state_frames[0];

            ESP_LOGI(TAG, "Entity %s spawned in slot %d. x: %f y: %f inst: %d", ent_def->name, i, ent->x, ent->y, ent->instance_id);

            ent->should_broadcast_spawn = should_broadcast;
            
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

static void update_timed_state(game_entity_t* ent, uint32_t now_ms)
{
    if (!ent->active || !ent->timed_state.active)
        return;

    if (now_ms >= ent->timed_state.end_time_ms) {
        ent->state = ent->timed_state.after_state;
        ent->current_animation = find_state_keyframes(ent, ent->state);
        ent->current_frame_idx = 0;
        ent->next_frame_ms = 0;
        ent->timed_state.active = false;
    }
}