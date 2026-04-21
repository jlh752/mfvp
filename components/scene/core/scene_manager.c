#include "stdint.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_random.h"

#include "datafiles.h"
#include "scene_file.h"
#include "manifest_file.h"
#include "../include/scene_internal.h"
#include "../include/scene_entities.h"

static const char *TAG = "scene_entities";

static manifest_entity_t* find_pet_definition();
static void populate_walkable_lookup();
static void spawn_pet();
static void spawn_bin();
static esp_err_t find_transition_location(int16_t* x, int16_t* y);

void scene_entities_populate(){
    populate_walkable_lookup();

    for(int i = 0; i < MAX_ENTITIES; i++){
        if(!entity_should_preserve(&scene.entities[i])){
            scene.entities[i].active = false;
        }
    }

    spawn_pet();

    for(int i = 0; i < scene.scene_data.entity_count; i++) {
        manifest_entity_t *ent_def = &scene.scene_data.entities[i];
        if (ent_def->type == ENTITY_TYPE_PET) continue;//can't spawn in pets via this mechanism
        int16_t x, y;
        tile_to_xy(ent_def->tile_location, &x, &y);
        spawn_entity(ent_def, x, y, false, false);
    }

    //spawn bin after entity spawn sequence in case level has custom bin
    spawn_bin();
}

static void spawn_pet(){
    bool pet_alive = find_pet() != NULL;
    if(!pet_alive){
        scene.active_pet = INVALID_ID;
        manifest_entity_t* pet_def = find_pet_definition();
        scene.active_pet = pet_def->id;
        
        int16_t x, y;
        if(find_transition_location(&x, &y) != ESP_OK){
            tile_to_xy(scene.scene_data.pet_start_index, &x, &y);
        }
        spawn_entity(pet_def, x, y, false, false);
    }
}

static void spawn_bin(){        
    bool found_bin = false;
    for (size_t i = 0; i < MAX_ENTITIES; i++) {
        if (scene.entities[i].active &&
            scene.entities[i].def &&
            scene.entities[i].def->has_click &&
            scene.entities[i].def->click.action == ACTION_BIN){
            found_bin = true;
            break;
        }
    }

    if(found_bin)
        return;

    //we need to spawn a bin based on the default def
    manifest_entity_t* bin_def = NULL;
    for(size_t i = 0; i < scene.manifest.entity_count; i++){
        if(scene.manifest.entities[i].has_click &&
            scene.manifest.entities[i].click.action == ACTION_BIN){
            bin_def = &scene.manifest.entities[i];
        }
    }

    if(bin_def == NULL)
        return;

    int16_t x, y;
    tile_to_xy(scene.scene_data.bin_index, &x, &y);
    spawn_entity(bin_def, x, y, false, false);
}

static esp_err_t find_transition_location(int16_t* x, int16_t* y){
    if(scene.previous_scene != INVALID_ID){
        for(size_t i = 0; i < scene.scene_data.entity_count; i++){
            manifest_entity_t* scene_ent = &scene.scene_data.entities[i];
            if(scene_ent->has_click && scene_ent->click.action == ACTION_SCENE_TRANSITION
                && scene_ent->click.data.transition.scene_destination == scene.previous_scene){
                    tile_to_xy(scene_ent->tile_location, x, y);
                    return ESP_OK;
                }
        }
    }
    return ESP_ERR_NOT_FOUND;
}

void find_entry_location_or_random(int16_t* x, int16_t* y){
    if(find_transition_location(x, y) == ESP_OK){
        return;
    }

    if(scene.walkable_count > 0){
        int rand_idx = esp_random() % scene.walkable_count;
        tile_to_xy(scene.walkable_indexes[rand_idx], x, y);
        return;
    }

    tile_to_xy(scene.scene_data.pet_start_index, x, y);
}

static manifest_entity_t* find_pet_definition(){
    //todo pull and store in gamedata
    for(size_t i = 0; i < scene.manifest.entity_count; i++){
        if(scene.manifest.entities[i].type == ENTITY_TYPE_PET){
            return &scene.manifest.entities[i];
        }
    }

    if(scene.active_pet == INVALID_ID){
        ESP_LOGE(TAG, "At least one pet in manifest is required");
    }
    return NULL;
}

static void populate_walkable_lookup(){
    if(scene.walkable_indexes){
        free(scene.walkable_indexes);
        scene.walkable_indexes = NULL;
        scene.walkable_count = 0;
    }

    int16_t walkable_count = 0;
    for(int i = 0; i < scene.scene_data.walkable_len; i++){
        if(scene.scene_data.walkable_map[i] == 1)
            walkable_count++;
    }
    scene.walkable_indexes = malloc(sizeof(int16_t) * walkable_count);
    scene.walkable_count = walkable_count;
    for(int i = 0, j = 0; i < scene.scene_data.walkable_len; i++){
        if(scene.scene_data.walkable_map[i] == 1){
            scene.walkable_indexes[j++] = i;
        }
    }
}