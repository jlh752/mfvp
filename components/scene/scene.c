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
#include "manifest_file.h"
#include "scene_file.h"
#include "game_state.h"
#include "manifest_file.h"
#include "sprite_manager.h"
#include "event_bus.h"

#define MANIFEST_PATH "S:/manifest.cbor"

static const char *TAG = "scene";
scene_ctx_t scene;

esp_err_t init_scene_manager(){
    scene.scene_state = SCENE_STATE_REGULAR;

    if (manifest_load(MANIFEST_PATH, &scene.manifest) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to load manifest");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Loaded manifest %d scenes and %d entities", scene.manifest.scene_count, scene.manifest.entity_count);

    //memset(&scene.entities, 0, sizeof(game_entity_t)*MAX_ENTITIES);
    //memset(&scene.ui_registry, 0, sizeof(ui_slot_t)*MAX_ENTITIES);

    scene_render_init();
    bind_bg_layer_touch();
    init_pet_entity();

    int8_t current_scene_idx = get_current_scene();
    scene_load(scene.manifest.scenes[current_scene_idx].src, &scene.scene_data);
    scene_entities_populate();
    populate_graphics();

    event_bus_register(scene_events_create_listener());

    init_game_loop();

    return ESP_OK;
}

esp_err_t load_scene(int8_t scene_index){
    if(scene.manifest.scene_count >= scene_index){
        return ESP_ERR_NOT_FOUND;
    }

    scene.scene_state = SCENE_STATE_TRANSITION;
    game_state_set(GAME_STATE_CUTSCENE);//disable interactions
    scene.transition_target_scene = scene_index;

    start_transition_animation(true);

    return ESP_OK;
}
