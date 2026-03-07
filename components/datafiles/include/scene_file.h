#pragma once
#include "manifest_file.h"
#include "lvgl.h"
#include "datafile_values.h"

typedef struct {
    sound_src_t sound_src[MAX_SCENE_SOUNDS];
    src_info_t src_info;
    int16_t dimensions[2];
    lv_color_t theme_col_1;
    lv_color_t theme_col_2;
    
    int8_t* bg_tiles;
    size_t bg_tile_count;
    
    int8_t* fg_tiles;
    size_t fg_tile_count;

    uint8_t* walkable_map;
    size_t walkable_len;

    manifest_entity_t* entities;
    size_t entity_count;

    int16_t pet_start_index;
    int16_t bin_index;
} scene_definition_t;