#include "stdint.h"
#include "stdbool.h"
#include "esp_log.h"
#include "scene.h"
#include "scene_fx.h"
#include "scene_entities.h"
#include "scene_render.h"
#include "scene_internal.h"
#include "scene_types.h"
#include "scene_events.h"
#include "scene_pathfinding.h"
#include "event_bus.h"
#include "game_state.h"
#include "datafiles.h"
#include "drv2605.h"
#include "sound.h"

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
            int result = spawn_entity_random(ent, true, true);
            if(result != INVALID_ID){
                ESP_LOGI(TAG, "Spawned NFC Entity: %s", ent->name);
                found = true;
            }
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
                ESP_LOGI(TAG, "Button %d %d", event->data.button.button, event->data.button.pressed);
                switch(event->data.button.button){
                    case BUTTON_TYPE_A:
                        if(event->data.button.pressed){
                            game_entity_t* pet = find_pet();
                            try_play_sound(pet, SOUND_CALL);
                            event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 58 };
                            event_bus_post(&haptic_ev);
                            event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_WARNING, .data.led.duration_ms = 2000 };
                            event_bus_post(&led_ev);

                            bool first = true;
                            for(int i = 0; i < MAX_ENTITIES; i++){
                                if(scene.entities[i].active && scene.entities[i].def->type == ENTITY_TYPE_FRIEND){
                                    bool success = try_path(&scene.entities[i], pet->x, pet->y, first);
                                    if(success)
                                        first = false;
                                }
                            }
                        }
                        break;
                    case BUTTON_TYPE_B:
                        if(event->data.button.pressed){
                            game_entity_t* bin = NULL;
                            for(int i = 0; i < MAX_ENTITIES; i++){
                                bool is_bin = scene.entities[i].def->has_click
                                    && scene.entities[i].def->click.action == ACTION_BIN;
                                if(scene.entities[i].active && is_bin){
                                    bin = &scene.entities[i];
                                    break;
                                }
                            }
                            if(bin){
                                for(int i = 0; i < MAX_ENTITIES; i++){
                                    if(scene.entities[i].active && scene.entities[i].can_be_cleaned){
                                        scene.entities[i].bin.going_in_bin = true;
                                        scene.entities[i].bin.target_instance_id = bin->instance_id;
                                    }
                                }
                            }
                        }
                        break;
                    case BUTTON_TYPE_C:
                        scene.allow_cravings = !event->data.button.pressed;
                        break;
                    default:
                        break;
                }
                
            break;
        case EVENT_TYPE_ENCODER:
                ESP_LOGI(TAG, "ENCODER %d %d", event->data.encoder.encoder, event->data.encoder.delta);
                switch(event->data.encoder.encoder){
                    case ENCODER_TYPE_A:
                            int16_t new_haptic_id = ((uint16_t)scene.debug_haptic_id + event->data.encoder.delta);
                            if(new_haptic_id < 1)
                                new_haptic_id += (1+HAPTIC_EFFECT_COUNT);
                            scene.debug_haptic_id = new_haptic_id % (1+HAPTIC_EFFECT_COUNT);
                            ESP_LOGI(TAG, "HAPTIC ID %d", scene.debug_haptic_id);
                        break;
                    default:
                        break;
                }
                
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
            fx_msg_t ping_msg = {
                .type = FX_PING,
                .x = event->data.move_request.x,
                .y = event->data.move_request.y
            };
            game_entity_t* pet = find_pet();
            if(pet->instance_id == event->data.move_request.instance_id){
                try_play_sound(find_pet(), SOUND_OK);
                event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_SUCCESS, .data.led.duration_ms = 1000, .data.led.loops = 2 };
                event_bus_post(&led_ev);
                event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 10 };
                event_bus_post(&haptic_ev);
            }
            scene_fx_enqueue(&ping_msg);
            break;
        case EVENT_TYPE_MOVE_REQUEST:
            ESP_LOGI(TAG, "move request x:%d y:%d inst: %d", event->data.move_request.x, event->data.move_request.y, event->data.move_request.instance_id);
            game_entity_t* target_ent = find_entity(event->data.move_request.instance_id);
            bool success = try_path(target_ent, event->data.move_request.x, event->data.move_request.y, true);
            if(!success){
                try_play_sound(target_ent, SOUND_NO);
                event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_DENIED, .data.led.duration_ms = 500 };
                event_bus_post(&led_ev);
                event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 54 };
                event_bus_post(&haptic_ev);
            }
            break;
        case EVENT_TYPE_ACTION_ACCEPTED:            
            fx_msg_t interact_msg = {
                .type = FX_INTERACT,
                .x = event->data.move_request.x,
                .y = event->data.move_request.y
            };
            scene_fx_enqueue(&interact_msg);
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
        case EVENT_TYPE_VOLUME_CHANGE:
            volume_indicator_show(event->data.volume);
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
        | EVENT_MASK(EVENT_TYPE_ENTITY_CLICK)
        | EVENT_MASK(EVENT_TYPE_ENCODER)
        | EVENT_MASK(EVENT_TYPE_MOVE_REQUEST)
        | EVENT_MASK(EVENT_TYPE_ENDCUTSCENE)
        | EVENT_MASK(EVENT_TYPE_CLOSEMENU)
        | EVENT_MASK(EVENT_TYPE_UNPAUSE)
        | EVENT_MASK(EVENT_TYPE_MOVE_ACCEPTED)
        | EVENT_MASK(EVENT_TYPE_ACTION_ACCEPTED)
        | EVENT_MASK(EVENT_TYPE_SCENE_TRANSITION)
        | EVENT_MASK(EVENT_TYPE_SCENE_TRANSITION_MIDWAY)
        | EVENT_MASK(EVENT_TYPE_SCENE_TRANSITION_CANCEL)
        | EVENT_MASK(EVENT_TYPE_VOLUME_CHANGE);

    listener.filter.states = 0;

    listener.ctx = &listener;

    return &listener;
}