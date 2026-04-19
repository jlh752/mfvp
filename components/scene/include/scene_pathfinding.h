#pragma once

#include <stdint.h>
#include "stdbool.h"
#include "scene_types.h"

bool try_path(game_entity_t* ent, uint16_t x, uint16_t y, bool should_broadcast);
bool find_path(game_entity_t *entity, int16_t target_tile_x, int16_t target_tile_y);
bool find_nearby_walkable_tile(game_entity_t *owner, int min_radius, int max_radius, int16_t *out_tx, int16_t *out_ty);
void cancel_entity_path(game_entity_t *ent);
void refresh_entity_path(game_entity_t *ent);
void refresh_all_paths();
void set_tile_walkable(int16_t x, int16_t y, bool walkable);
