#pragma once
#include "manifest_file.h"

typedef struct {
    src_info_t src_info;
    int16_t dimensions[2];
    
    int8_t* bg_tiles;
    size_t bg_tile_count;
    
    int8_t* fg_tiles;
    size_t fg_tile_count;

    uint8_t* walkable_map;//this is a bit packed list of tile index walkability
    size_t walkable_len;

    manifest_entity_t* entities;
    size_t entity_count;

    int8_t pet_start_index;
} scene_definition_t;