#ifndef SPRITE_MANAGER_H
#define SPRITE_MANAGER_H

#include "lvgl.h"
#include "esp_err.h"

typedef struct {
    lv_img_dsc_t desc;
    void *buffer;
} sprite_asset_t;

sprite_asset_t* sprite_get_asset(const char* lvgl_path);
lv_obj_t* sprite_create_tile(lv_obj_t* parent, sprite_asset_t* asset,
    uint16_t tile_w, uint16_t tile_h, uint16_t index);
void sprite_set_tile_index(lv_obj_t* tile, sprite_asset_t* asset,
    uint16_t tile_w, uint16_t tile_h, uint16_t index);
void canvas_blit_tile(lv_obj_t *canvas, sprite_asset_t *asset,
    uint16_t tile_w, uint16_t tile_h,
    uint16_t tile_index, int dst_x, int dst_y);
void sprite_free(sprite_asset_t* asset);

#endif