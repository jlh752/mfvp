#include "sprite_manager.h"
#include <stdio.h>
#include <sys/stat.h>
#include "esp_heap_caps.h"
#include "esp_log.h"

static const char *TAG = "sprite_mgr";

sprite_asset_t* sprite_load_to_psram(const char* path) {
    struct stat st;
    if (stat(path, &st) != 0) return NULL;

    uint8_t* full_buffer = heap_caps_malloc(st.st_size, MALLOC_CAP_SPIRAM);
    if (!full_buffer) return NULL;

    FILE* f = fopen(path, "rb");
    fread(full_buffer, 1, st.st_size, f);
    fclose(f);

    sprite_asset_t* asset = malloc(sizeof(sprite_asset_t));
    
    lv_img_header_t* header = (lv_img_header_t*)full_buffer;

    asset->buffer = full_buffer; 
    asset->desc.header = *header;
    asset->desc.data_size = st.st_size - sizeof(lv_img_header_t);
    
    //skip header
    asset->desc.data = full_buffer + sizeof(lv_img_header_t);

    ESP_LOGI(TAG, "Loaded Spritesheet: %dx%d, CF: %d", 
             asset->desc.header.w, asset->desc.header.h, asset->desc.header.cf);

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