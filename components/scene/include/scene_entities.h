#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "scene_types.h"

int spawn_entity(manifest_entity_t* ent_def, int16_t x, int16_t y, bool should_broadcast, bool can_be_cleaned);
int spawn_entity_random(manifest_entity_t* ent_def, bool should_broadcast, bool can_be_cleaned);
void scene_entities_populate();
void update_entities(uint32_t dt, uint32_t now_ms);
void bind_bg_layer_touch();
bool process_entity_click(const event_t *event);
game_entity_t* find_entity(int16_t instance_id);
int find_entity_index(int16_t instance_id);
game_entity_t* find_pet();
bool entity_in_spot(int16_t x, int16_t y);
game_entity_t* find_entity_near_entity(game_entity_t* ent, int16_t radius, const entity_type_t *types, int type_count, bool empty_hands);

bool entity_should_preserve(const game_entity_t* ent);
void reset_entity_for_new_scene(game_entity_t* ent);
void destroy_entity_fully(int idx);

bool is_entity_offscreen(game_entity_t *ent);
void tile_to_xy(int16_t index, int16_t* x, int16_t* y);

animation_state_keyframes_t* find_state_keyframes(game_entity_t* entity, entity_state_t state);
void change_entity_state(game_entity_t* entity, entity_state_t state);

void update_character_entity(game_entity_t *pet, uint32_t dt, uint32_t now_ms,
    uint8_t* paths_started_this_frame, uint8_t* pickup_attempts_this_frame);
void update_toy_entity(game_entity_t *toy, uint32_t dt, uint32_t now_ms);

void find_entry_location_or_random(int16_t* x, int16_t* y);

bool try_play_sound(game_entity_t* ent, sound_type_t sound);