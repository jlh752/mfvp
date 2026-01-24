#include "stdint.h"
#include "../include/scene_entities.h"
#include "../include/scene_internal.h"

void tile_to_xy(int16_t index, int16_t* x, int16_t* y){
    int16_t index_x = index % scene.scene_data.dimensions[0];
    *x = index_x * scene.scene_data.src_info.tile_dimensions[0];
    int16_t current_row = index / scene.scene_data.dimensions[0];
    *y = current_row * scene.scene_data.src_info.tile_dimensions[1];
}

bool is_entity_offscreen(game_entity_t *ent){
    int16_t tw = scene.scene_data.src_info.tile_dimensions[0];
    int16_t th = scene.scene_data.src_info.tile_dimensions[1];
    int16_t w = scene.scene_data.dimensions[0]*tw;
    int16_t h = scene.scene_data.dimensions[1]*th;

    return ent->x < -tw/2 || ent->y < -th/2 ||
           ent->x > w + tw/2 || ent->y > h + th/2;
}