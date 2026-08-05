#include "esp_log.h"
#include "esp_err.h"
#include "esp_heap_caps.h"

#include "scene.h"
#include "scene_internal.h"
#include "scene_loop.h"
#include "scene_render.h"
#include "scene_events.h"
#include "scene_entities.h"
#include "datafiles.h"
#include "datafile_values.h"
#include "manifest_file.h"
#include "scene_file.h"
#include "game_state.h"
#include "manifest_file.h"
#include "sprite_manager.h"
#include "event_bus.h"
#include "sound.h"

#define MANIFEST_PATH "S:/manifest.cbor"

static const char *TAG = "scene";
scene_ctx_t scene;

static void register_sounds(sound_src_t* sounds, int16_t max_sounds);

esp_err_t init_scene_manager(scene_params_t* cfg){
    scene.scene_state = SCENE_STATE_REGULAR;
    scene.allow_cravings = cfg->allow_cravings;
    scene.debug_haptic_id = 1;

    if (manifest_load(MANIFEST_PATH, &scene.manifest) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to load manifest");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Loaded manifest %d scenes and %d entities", scene.manifest.scene_count, scene.manifest.entity_count);

    register_sounds(scene.manifest.sound_src, MAX_SOUNDS);
    create_layers();
    //init_heap_label();
    volume_indicator_init();
    splash_init();
    event_t snd_ev = {.type = EVENT_TYPE_PLAY_SOUND};
    snd_ev.data.sound.sound_id = 0;
    event_bus_post(&snd_ev);

    bind_bg_layer_touch();

    load_game_state();
    int8_t current_scene_idx = get_current_scene();
    scene_load(scene.manifest.scenes[current_scene_idx].src, &scene.scene_data, &scene.manifest);
    scene.current_scene = current_scene_idx;
    scene.previous_scene = INVALID_ID;
    create_entity_layers();
    scene_entities_populate();
    populate_tiles();
    event_bus_register(scene_events_create_listener());
    register_sounds(scene.scene_data.sound_src, MAX_SCENE_SOUNDS);

    init_game_loop();

    event_bus_post(&(event_t){ .type = EVENT_TYPE_SCENE_BOOTED });

    return ESP_OK;
}

esp_err_t load_scene(int8_t scene_index){
    if(scene.manifest.scene_count <= scene_index){
        return ESP_ERR_NOT_FOUND;
    }

    scene.scene_state = SCENE_STATE_TRANSITION;
    game_state_set(GAME_STATE_CUTSCENE);//disable interactions
    ESP_LOGI(TAG, "load_Scene %d", scene_index);
    scene.transition_target_scene = scene_index;

    start_transition_animation(true);

    return ESP_OK;
}

void transition_scene(){
    bool preserve_map[MAX_ENTITIES] = {0};
    for(int i = 0; i < MAX_ENTITIES; i++){
        preserve_map[i] = entity_should_preserve(&scene.entities[i]);
        if(!preserve_map[i]){
            destroy_entity_fully(i);
        }else{
            reset_entity_for_new_scene(&scene.entities[i]);
        }
    }

    scene_definition_t next_scene_data;
    memset(&next_scene_data, 0, sizeof(scene_definition_t));
    if (scene_load(scene.manifest.scenes[scene.transition_target_scene].src, &next_scene_data, &scene.manifest) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to load next scene!");
        return;
    }

    set_current_scene(scene.transition_target_scene);

    sprite_asset_t* next_tileset = sprite_get_asset(next_scene_data.src_info.tile_src);

    for(int i = 0; i < MAX_ENTITIES; i++){
        if(!preserve_map[i]){
            continue;
        }

        if(scene.ui_registry[i].graphics_obj){
            lv_obj_set_parent(scene.ui_registry[i].graphics_obj, scene.entity_layer_holder);
        }
    }

    lv_obj_clean(scene.fg_layer);

    for(int i = 0; i < scene.entity_layer_count; i++){
        lv_obj_clean(scene.entities_layers[i]);
    }

    if(scene.scene_tiles){
        sprite_free(scene.scene_tiles);
    }

    if(scene.walkable_indexes){
        free(scene.walkable_indexes);
        scene.walkable_indexes = NULL;
        scene.walkable_count = 0;
    }

    scene_free(&scene.scene_data);

    scene.scene_data = next_scene_data;
    scene.scene_tiles = next_tileset;

    if (scene.bg_canvas_buf) {
        heap_caps_free(scene.bg_canvas_buf);
        scene.bg_canvas_buf = NULL;
    }

    scene.previous_scene = scene.current_scene;
    scene.current_scene = scene.transition_target_scene;

    create_entity_layers();
    populate_tiles();

    for(int i = 0; i < MAX_ENTITIES; i++){
        if(!scene.entities[i].active) continue;

        game_entity_t* ent = &scene.entities[i];

        if(preserve_map[i]){
            if(scene.ui_registry[i].graphics_obj){
                assign_entity_to_layer(&scene.ui_registry[i], scene.entities[i].y);
            }

            int16_t x, y;
            find_entry_location_or_random(&x, &y);
            ent->x = (float)x;
            ent->y = (float)y;
        }
    }

    audio_clear_scene_registry();
    register_sounds(scene.scene_data.sound_src, MAX_SCENE_SOUNDS);
    
    //inform logic side
    event_bus_post(&(event_t){ .type = EVENT_TYPE_SCENE_TRANSITION_MIDWAY });
}

static void register_sounds(sound_src_t* sounds, int16_t max_sounds){
    for(int i = 0; i < max_sounds; i++){
        if(sounds[i].path){
            audio_register_sound(sounds[i].id, sounds[i].path, sounds[i].max_instances);
        }
    }
}