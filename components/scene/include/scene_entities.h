#pragma once

#include <stdint.h>
#include "scene_types.h"

void change_entity_state(game_entity_t *entity, entity_state_t state);
void spawn_entity(manifest_entity_t* ent_def, int16_t x, int16_t y);
esp_err_t init_pet_entity();
void scene_entities_populate();
void update_entities(uint32_t dt);
void bind_bg_layer_touch();