#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "scene_types.h"

void change_entity_state(game_entity_t *entity, entity_state_t state);
int spawn_entity(manifest_entity_t* ent_def, int16_t x, int16_t y, bool should_broadcast);
int spawn_entity_random(manifest_entity_t* ent_def, bool should_broadcast);
void scene_entities_populate();
void update_entities(uint32_t dt, uint32_t now_ms);
void bind_bg_layer_touch();
void update_timed_state(game_entity_t *ent, uint32_t now_ms);
void process_entity_click(const event_t *event);
game_entity_t* find_entity(int16_t instance_id);
void drop_held_item(game_entity_t *item, game_entity_t *owner);