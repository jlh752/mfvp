#ifndef SPRITE_MANAGER_H
#define SPRITE_MANAGER_H

#include "lvgl.h"
#include "esp_err.h"

typedef struct {
    lv_img_dsc_t desc;
    void *buffer;
} sprite_asset_t;

/**
 * @brief Load a .bin image from SD card into PSRAM
 * @param path Full path to file (e.g. "/sdcard/tiles.bin")
 * @param w Width of the image
 * @param h Height of the image
 * @param has_alpha If true, uses CF_TRUE_COLOR_ALPHA, else CF_TRUE_COLOR
 * @return Pointer to sprite_asset_t or NULL on failure
 */
sprite_asset_t* sprite_load_to_psram(const char* path);

/**
 * @brief Create an image object from a spritesheet with a specific tile offset
 */
lv_obj_t* sprite_create_tile(lv_obj_t* parent, sprite_asset_t* asset, uint16_t tile_w, uint16_t tile_h, uint16_t index);

/**
 * @brief Free a sprite and its PSRAM buffer
 */
void sprite_free(sprite_asset_t* asset);

#endif