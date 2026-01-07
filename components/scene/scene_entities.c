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
static void populate_pet();
static void tile_to_xy(int16_t index, int16_t* x, int16_t* y);
static void game_bg_touch_cb(lv_event_t* e);

void update_entities(uint32_t dt){
    update_pet_entity(&scene.pet, dt); 
    for (int i = 0; i < scene.entity_count; i++) {
        game_entity_t *ent = &scene.entities[i];
        
        switch(ent->def->type) {
            case ENTITY_TYPE_TOY: update_toy_entity(ent, dt); break;
            case ENTITY_TYPE_FRIEND: update_friend_entity(ent, dt); break;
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

void spawn_entity(manifest_entity_t* ent_def, int16_t x, int16_t y){
    /* game_entity_t entity;
    entity.def = ent_def;
    entity.x = x;
    entity.y = y;
    entity_init_graphics(&entity);
    return entity; */
    //todo need to create instance, expand entity storage in scene, and add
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
            scene.pet.def = ent;
            entity_init_graphics(&scene.pet);
            break;
        }
    }
    if(scene.active_pet == INVALID_ID){
        ESP_LOGE(TAG, "At least one pet in manifest is required");
        return ESP_FAIL;
    }
    return ESP_OK;
}

void scene_entities_populate(){
    scene.entity_count = scene.scene_data.entity_count;
    scene.entities = heap_caps_malloc(
        sizeof(game_entity_t)*scene.entity_count,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    for (int i = 0; i < scene.scene_data.entity_count; i++) {
        manifest_entity_t *ent_def = &scene.scene_data.entities[i];
        if(ent_def->type != ENTITY_TYPE_PET){//can't spawn in pets via this mechanism
            sprite_asset_t* sprite = sprite_get_asset(ent_def->src_info.tile_src);
            lv_obj_t* ent_obj = sprite_create_tile(scene.entities_layer, 
                sprite,
                ent_def->src_info.tile_dimensions[0],
                ent_def->src_info.tile_dimensions[1],
                1
            );
            scene.entities[i].def = ent_def;
            scene.entities[i].graphics_obj = ent_obj;
            if(ent_def->state_frame_count > 0)
                scene.entities[i].current_animation = &ent_def->state_frames[0];
        }
    }

    populate_pet();
}

static void populate_pet(){
    if(scene.previous_scene != INVALID_ID){
        bool found_transition = false;
        for(size_t i = 0; i < scene.scene_data.entity_count; i++){
            manifest_entity_t* ent = &scene.scene_data.entities[i];
            if(ent->has_click && ent->click.action == ACTION_SCENE_TRANSITION
                && ent->click.data.transition.scene_destination == scene.previous_scene){
                    found_transition = true;
                    int16_t x, y;
                    tile_to_xy(ent->tile_location, &x, &y);
                    scene.pet.x = x;
                    scene.pet.y = y;
                }
        }
        if(!found_transition){
            int16_t x, y;
            tile_to_xy(scene.scene_data.pet_start_index, &x, &y);
            scene.pet.x = x;
            scene.pet.y = y;
        }
    }
    //todo pet wander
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