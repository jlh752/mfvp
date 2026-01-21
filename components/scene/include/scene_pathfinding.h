#pragma once

#include <stdint.h>
#include "scene_types.h"

bool find_path(game_entity_t *entity, int16_t target_tile_x, int16_t target_tile_y);
bool find_nearby_walkable_tile(game_entity_t *owner, int min_radius, int max_radius, int16_t *out_tx, int16_t *out_ty);