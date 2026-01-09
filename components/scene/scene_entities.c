#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_err.h"
#include "stdint.h"
#include "math.h"
#include "lvgl.h"

#include "scene_internal.h"
#include "scene_types.h"
#include "scene_entities.h"
#include "scene_render.h"
#include "game_state.h"
#include "datafiles.h"

static const char *TAG = "scene_entities";

static void update_pet_entity(game_entity_t *pet, uint32_t dt);
static void update_toy_entity(game_entity_t *toy, uint32_t dt);
static void update_friend_entity(game_entity_t *friend, uint32_t dt);
static void tile_to_xy(int16_t index, int16_t* x, int16_t* y);
static void game_bg_touch_cb(lv_event_t* e);

void update_entities(uint32_t dt){
    for (int i = 0; i < MAX_ENTITIES; i++) {
        game_entity_t *slot = &scene.entities[i];
        if (!slot->active) continue;

        switch(slot->def->type) {
            case ENTITY_TYPE_PET: update_pet_entity(slot, dt); break;
            case ENTITY_TYPE_TOY: update_toy_entity(slot, dt); break;
            case ENTITY_TYPE_FRIEND: update_friend_entity(slot, dt); break;
            default: break;
        }
    }
}

void change_entity_state(game_entity_t* entity, entity_state_t state){
    //ESP_LOGI(TAG, "STATE %d %d", entity->state, state);
    if(entity->state != state){
        for(int i = 0; i < entity->def->state_frame_count; i++){
            if(entity->def->state_frames[i].state == state){
                entity->current_animation = &entity->def->state_frames[i];
                entity->current_frame_idx = 0;
                entity->next_frame_ms = 0;
                break;
            }
        }
        entity->state = state;
    }
}


int spawn_entity(manifest_entity_t* ent_def, int16_t x, int16_t y) {
    for (int i = PET_ENTITY_ID+1; i < MAX_ENTITIES; i++) {
        if (!scene.entities[i].active) {
            
            scene.entities[i].active = true;
            scene.entities[i].def = ent_def;
            scene.entities[i].x = (float)x;
            scene.entities[i].y = (float)y;
            scene.entities[i].state = ENTITY_STATE_IDLE;
            scene.entities[i].instance_id = ++scene.next_instance_id;//realistically not gonna overflow

            if(ent_def->state_frame_count > 0)
                scene.entities[i].current_animation = &ent_def->state_frames[0];
            scene.entities[i].path.active = false;

            ESP_LOGI(TAG, "Entity %s spawned in slot %d", ent_def->name, i);
            
            return i;
        }
    }

    ESP_LOGW(TAG, "Failed to spawn entity: No empty slots available!");
    return -1;
}

void bind_bg_layer_touch(){
    lv_obj_add_event_cb(scene.bg_layer, game_bg_touch_cb, LV_EVENT_RELEASED, NULL);
}

static void game_bg_touch_cb(lv_event_t *e)
{
    lv_point_t p;
    lv_indev_get_point(lv_indev_get_act(), &p);

    event_t ev = {.type = EVENT_TYPE_MOVE_REQUEST};
    ev.data.touch.x = p.x;
    ev.data.touch.y = p.y;
    ev.data.touch.pressed = true;

    event_bus_post(&ev);
}

esp_err_t init_pet_entity(){
    scene.active_pet = INVALID_ID;
    for(size_t i = 0; i < scene.manifest.entity_count; i++){
        if(scene.manifest.entities[i].type == ENTITY_TYPE_PET){
            manifest_entity_t* ent = &scene.manifest.entities[i];
            scene.active_pet = ent->id;
            scene.entities[PET_ENTITY_ID].def = ent;
            scene.entities[PET_ENTITY_ID].active = true;
            scene.entities[PET_ENTITY_ID].instance_id = ++scene.next_instance_id;
            break;
        }
    }
    if(scene.active_pet == INVALID_ID){
        ESP_LOGE(TAG, "At least one pet in manifest is required");
        return ESP_FAIL;
    }
    return ESP_OK;
}

//todo initialize entity func to remove duplicate logic

void scene_entities_populate(){
    //spawn the pet in the correct spot
    scene.entities[PET_ENTITY_ID].active = true;
    scene.entities[PET_ENTITY_ID].state = ENTITY_STATE_IDLE;
    if(scene.entities[PET_ENTITY_ID].def->state_frame_count > 0)
        scene.entities[PET_ENTITY_ID].current_animation = &scene.entities[PET_ENTITY_ID].def->state_frames[0];
    
    if(scene.previous_scene != INVALID_ID){
        bool found_transition = false;
        for(size_t i = 0; i < scene.scene_data.entity_count; i++){
            manifest_entity_t* ent = &scene.scene_data.entities[i];
            if(ent->has_click && ent->click.action == ACTION_SCENE_TRANSITION
                && ent->click.data.transition.scene_destination == scene.previous_scene){
                    found_transition = true;
                    int16_t x, y;
                    tile_to_xy(ent->tile_location, &x, &y);
                    scene.entities[PET_ENTITY_ID].x = x;
                    scene.entities[PET_ENTITY_ID].y = y;
                }
        }
        if(!found_transition){
            int16_t x, y;
            tile_to_xy(scene.scene_data.pet_start_index, &x, &y);
            scene.entities[PET_ENTITY_ID].x = x;
            scene.entities[PET_ENTITY_ID].y = y;
        }
    }
    //todo pet wander

    for(int i = PET_ENTITY_ID+1; i < MAX_ENTITIES; i++) {
        scene.entities[i].active = false; 
    }

    for(int i = 0; i < scene.scene_data.entity_count; i++) {
        scene.entities[i].active = false;
        manifest_entity_t *ent_def = &scene.scene_data.entities[i];
        if (ent_def->type == ENTITY_TYPE_PET) continue;//can't spawn in pets via this mechanism
        int16_t x, y;
        tile_to_xy(ent_def->tile_location, &x, &y);
        spawn_entity(ent_def, x, y);
}
}

static void update_pet_entity(game_entity_t *pet, uint32_t dt) {
    if (!pet->path.active) return;

    coord_t target = pet->path.steps[pet->path.current_index];
    float speed = scene.scene_data.src_info.tile_dimensions[0] * (float)pet->def->speed * (dt / 1000.0f);

    if (target.x > pet->x) change_entity_state(pet, ENTITY_STATE_WALK_R);
    else if (target.x < pet->x) change_entity_state(pet, ENTITY_STATE_WALK_L);
    else if (target.y > pet->y) change_entity_state(pet, ENTITY_STATE_WALK_D);
    else if (target.y < pet->y) change_entity_state(pet, ENTITY_STATE_WALK_U);

    if (fabs(pet->x - target.x) < speed) pet->x = target.x;
    else pet->x += (target.x > pet->x) ? speed : -speed;

    if (fabs(pet->y - target.y) < speed) pet->y = target.y;
    else pet->y += (target.y > pet->y) ? speed : -speed;

    if (pet->x == target.x && pet->y == target.y) {
        pet->path.current_index++;
        if (pet->path.current_index >= pet->path.count) {
            pet->path.active = false;
            change_entity_state(pet, ENTITY_STATE_IDLE);
        }
    }
}

static void update_toy_entity(game_entity_t *toy, uint32_t dt) {
    if (toy->is_held) {
        
    } else if (fabs(toy->velocity_x) > 0) {
        
    } else if (fabs(toy->velocity_y) > 0) {
        
    }
}

static void update_friend_entity(game_entity_t *friend, uint32_t dt) {
    
}

static void tile_to_xy(int16_t index, int16_t* x, int16_t* y){
    int16_t index_x = index % scene.scene_data.dimensions[0];
    *x = index_x * scene.scene_data.src_info.tile_dimensions[0];
    int16_t current_row = index / scene.scene_data.dimensions[0];
    *y = current_row * scene.scene_data.src_info.tile_dimensions[1];
}