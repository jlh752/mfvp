#include "stdint.h"
#include "stdbool.h"
#include "esp_log.h"
#include "scene.h"
#include "scene_entities.h"
#include "scene_render.h"
#include "scene_internal.h"
#include "scene_types.h"
#include "scene_events.h"
#include "scene_pathfinding.h"
#include "event_bus.h"
#include "game_state.h"

static const char *TAG = "scene_events";

static void process_nfc(const event_t* event) {
    const char* nfc_name = event->data.nfc.text;
    ESP_LOGI(TAG, "process_nfc: %s", nfc_name);
    bool found = false;
    for (size_t i = 0; i < scene.manifest.entity_count; i++) {
        if(scene.manifest.entities[i].type == ENTITY_TYPE_PET)
            continue;
        if (strcmp(scene.manifest.entities[i].name, nfc_name) == 0) {
            manifest_entity_t *ent = &scene.manifest.entities[i];
            spawn_entity_random(ent, true);
            ESP_LOGI(TAG, "Spawned NFC Entity: %s", ent->name);
            found = true;
            break;
        }
    }
    if(!found){
        ESP_LOGW(TAG, "unable to match nfc with entity: %s", nfc_name);
    }
}

static void on_event(void *ctx, const event_t *event)
{
    switch (event->type) {
        case EVENT_TYPE_UI_ACTION:
            ESP_LOGI(TAG, "ui target:%d data:%d",
                event->data.ui.target, event->data.ui.value);
            break;
        case EVENT_TYPE_NFC_READ:
            game_state_t game_state = game_state_get();
            if (game_state == GAME_STATE_PAUSED || game_state == GAME_STATE_CUTSCENE || game_state == GAME_STATE_MENU) {
                ESP_LOGI(TAG, "Deferring NFC (paused)");
                memcpy(&scene.deferred_nfc, event, sizeof(event_t));
                scene.has_deferred_nfc = true;
            } else {
                process_nfc(event);
            }
            break;

        case EVENT_TYPE_NFC_REMOVED:
            scene.has_deferred_nfc = false;
            break;
        case EVENT_TYPE_BUTTON:
        
            break;
        case EVENT_TYPE_ENDCUTSCENE://perhaps these can be logically simplified in the events system
        case EVENT_TYPE_CLOSEMENU:
        case EVENT_TYPE_UNPAUSE:
                //process deferred nfc
                if(scene.has_deferred_nfc){
                    ESP_LOGI(TAG, "Replaying deferred NFC event");
                    process_nfc(&scene.deferred_nfc);
                    scene.has_deferred_nfc = false;
                }
            break;
        case EVENT_TYPE_MOVE_ACCEPTED:
            game_entity_t* accept_ent = find_entity(event->data.move_request.instance_id);
            if(accept_ent){
                accept_ent->timed_state.active = false;
            }
            play_move_fx(event->data.move_request.x, event->data.move_request.y);
            break;
        case EVENT_TYPE_MOVE_REQUEST:
            ESP_LOGI(TAG, "move request x:%d y:%d",
                event->data.move_request.x, event->data.move_request.y);
            int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
            int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];

            int16_t target_tile_x = event->data.move_request.x / tile_w;
            int16_t target_tile_y = event->data.move_request.y / tile_h;
            game_entity_t* target_ent = find_entity(event->data.move_request.instance_id);

            if(target_ent){
                bool path_found = find_path(target_ent, target_tile_x, target_tile_y);
                if (path_found) {
                    ESP_LOGI(TAG, "Path found! Moving to tile [%d, %d]", target_tile_x, target_tile_y);
                    event_t ev = {.type = EVENT_TYPE_MOVE_ACCEPTED};
                    ev.data.move_request.x = target_tile_x;
                    ev.data.move_request.y = target_tile_y;
                    ev.data.move_request.instance_id = event->data.move_request.instance_id;
                    event_bus_post(&ev);
                } else {
                    ESP_LOGW(TAG, "Target tile [%d, %d] is unreachable or unwalkable", target_tile_x, target_tile_y);
                    event_bus_post(&(event_t){ .type = EVENT_TYPE_MOVE_REJECTED });
                }
            }
            break;
        case EVENT_TYPE_ENTITY_CLICK:
        ESP_LOGI(TAG, "EVENT entity %d %d", event->type, event->data.ui.target);
            process_entity_click(event);
            break;
        case EVENT_TYPE_SCENE_TRANSITION_MIDWAY:
            scene_entities_populate();
            break;
        case EVENT_TYPE_SCENE_TRANSITION:
            ESP_LOGI(TAG, "event %d!", event->data.scene_transition.scene_destination);
            load_scene(event->data.scene_transition.scene_destination);
            break;
        default:
            break;
    }
}

const event_listener_t *scene_events_create_listener()
{
    static event_listener_t listener;

    listener.on_event = on_event;

    listener.filter.events = EVENT_MASK(EVENT_TYPE_NFC_READ)
        | EVENT_MASK(EVENT_TYPE_NFC_REMOVED)
        | EVENT_MASK(EVENT_TYPE_UI_ACTION)
        | EVENT_MASK(EVENT_TYPE_BUTTON)
        | EVENT_MASK(EVENT_TYPE_MOVE_REQUEST)
        | EVENT_MASK(EVENT_TYPE_ENDCUTSCENE)
        | EVENT_MASK(EVENT_TYPE_CLOSEMENU)
        | EVENT_MASK(EVENT_TYPE_UNPAUSE)
        | EVENT_MASK(EVENT_TYPE_MOVE_ACCEPTED)
        | EVENT_MASK(EVENT_TYPE_SCENE_TRANSITION_MIDWAY);

    listener.filter.states = 0;

    listener.ctx = &listener;

    return &listener;
}