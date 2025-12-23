#include "sprite_manager.h"
#include <stdlib.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "lvgl_fs.h"
#include "lvgl.h"

static const char *TAG = "sprite_mgr";

sprite_asset_t* sprite_load_to_psram(const char* lvgl_path)
{
    uint8_t *file_buf = NULL;
    size_t file_size = 0;

    if (!lvgl_fs_read_file(lvgl_path, &file_buf, &file_size)) {
        ESP_LOGE(TAG, "Failed to load sprite: %s", lvgl_path);
        return NULL;
    }

    uint8_t *psram_buf = heap_caps_malloc(file_size, MALLOC_CAP_SPIRAM);
    if (!psram_buf) {
        ESP_LOGE(TAG, "PSRAM alloc failed (%d bytes)", file_size);
        free(file_buf);
        return NULL;
    }

    memcpy(psram_buf, file_buf, file_size);
    free(file_buf);

    lv_img_header_t *header = (lv_img_header_t *)psram_buf;

    sprite_asset_t *asset = malloc(sizeof(sprite_asset_t));
    if (!asset) {
        heap_caps_free(psram_buf);
        return NULL;
    }

    asset->buffer = psram_buf;
    asset->desc.header = *header;
    asset->desc.data_size = file_size - sizeof(lv_img_header_t);
    asset->desc.data = psram_buf + sizeof(lv_img_header_t);

    ESP_LOGI(TAG, "Loaded spritesheet %s (%dx%d CF=%d)",
             lvgl_path,
             asset->desc.header.w,
             asset->desc.header.h,
             asset->desc.header.cf);

    return asset;
}

lv_obj_t* sprite_create_tile(lv_obj_t* parent, sprite_asset_t* asset, uint16_t tile_w, uint16_t tile_h, uint16_t index) {
    uint16_t tiles_per_row = asset->desc.header.w / tile_w;
    uint16_t col = index % tiles_per_row;
    uint16_t row = index / tiles_per_row;

    lv_obj_t* img = lv_img_create(parent);
    lv_img_set_src(img, &asset->desc);
    lv_obj_set_size(img, tile_w, tile_h);
    
    lv_img_set_offset_x(img, -(col * tile_w));
    lv_img_set_offset_y(img, -(row * tile_h));
    
    return img;
}

void sprite_free(sprite_asset_t* asset) {
    if (asset) {
        heap_caps_free(asset->buffer);
        free(asset);
    }
}