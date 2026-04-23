#include "sprite_manager.h"
#include <stdlib.h>
#include <string.h>
#include "sys/queue.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "lvgl_fs.h"
#include "lvgl.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "sprite_mgr";

typedef struct asset_node {
    char name[32];
    sprite_asset_t *asset;
    uint32_t ref_count;
    SLIST_ENTRY(asset_node) next;
} asset_node_t;

static SLIST_HEAD(asset_list_head, asset_node) cache_head = SLIST_HEAD_INITIALIZER(cache_head);
static sprite_asset_t* sprite_load_to_psram(const char* lvgl_path);

sprite_asset_t* sprite_get_asset(const char* lvgl_path) 
{
    asset_node_t *node;

    //try cache
    SLIST_FOREACH(node, &cache_head, next) {
        if (strcmp(node->name, lvgl_path) == 0) {
            ESP_LOGI(TAG, "Cache hit for: %s", lvgl_path);
            node->ref_count++;
            return node->asset;
        }
    }

    //cache miss
    sprite_asset_t *new_asset = sprite_load_to_psram(lvgl_path);
    if (!new_asset) return NULL;

    //cache
    asset_node_t *new_node = malloc(sizeof(asset_node_t));
    strncpy(new_node->name, lvgl_path, sizeof(new_node->name) - 1);
    new_node->asset = new_asset;
    new_node->ref_count = 1;

    SLIST_INSERT_HEAD(&cache_head, new_node, next);
    
    return new_asset;
}


lv_obj_t* sprite_create_tile(lv_obj_t* parent, sprite_asset_t* asset, uint16_t tile_w, uint16_t tile_h, uint16_t index)
{
    if (!parent || !asset || tile_w == 0 || tile_h == 0) return NULL;
    if (asset->desc.header.w < tile_w || asset->desc.header.h < tile_h) return NULL;

    uint16_t tiles_per_row = asset->desc.header.w / tile_w;
    uint16_t tiles_per_col = asset->desc.header.h / tile_h;
    uint16_t max_tiles = tiles_per_row * tiles_per_col;

    if (index >= max_tiles) {
        ESP_LOGE(TAG, "Tile index %d out of range (max %d)", index, max_tiles - 1);
        return NULL;
    }

    uint16_t col = index % tiles_per_row;
    uint16_t row = index / tiles_per_row;

    lv_obj_t* img = lv_img_create(parent);
    lv_img_set_src(img, &asset->desc);
    lv_obj_set_size(img, tile_w, tile_h);
    lv_img_set_offset_x(img, -(col * tile_w));
    lv_img_set_offset_y(img, -(row * tile_h));

    return img;
}

void sprite_set_tile_index(lv_obj_t* tile, sprite_asset_t* asset, uint16_t tile_w, uint16_t tile_h, uint16_t index)
{
    if (!tile || !asset || tile_w == 0 || tile_h == 0) return;
    if (asset->desc.header.w < tile_w || asset->desc.header.h < tile_h) return;

    uint16_t tiles_per_row = asset->desc.header.w / tile_w;
    uint16_t tiles_per_col = asset->desc.header.h / tile_h;
    uint16_t max_tiles = tiles_per_row * tiles_per_col;

    if (index >= max_tiles) {
        ESP_LOGE(TAG, "Tile index %d out of range (max %d)", index, max_tiles - 1);
        return;
    }

    uint16_t col = index % tiles_per_row;
    uint16_t row = index / tiles_per_row;

    lv_obj_set_size(tile, tile_w, tile_h);
    lv_img_set_offset_x(tile, -(col * tile_w));
    lv_img_set_offset_y(tile, -(row * tile_h));
}

void canvas_blit_tile(
    lv_obj_t *canvas, 
    sprite_asset_t *asset, 
    uint16_t tile_w, 
    uint16_t tile_h, 
    uint16_t tile_index, 
    int dst_x, 
    int dst_y
) {
    lv_img_dsc_t *canvas_img = lv_canvas_get_img(canvas);
    
    const int BPP = 3; //ARGB8565

    uint8_t *canvas_buf = (uint8_t *)canvas_img->data;
    uint8_t *sheet_buf = (uint8_t *)asset->desc.data;
    
    uint16_t sheet_w = asset->desc.header.w;
    uint16_t canvas_w = canvas_img->header.w;
    
    uint16_t tiles_per_row = sheet_w / tile_w;
    uint16_t src_x = (tile_index % tiles_per_row) * tile_w;
    uint16_t src_y = (tile_index / tiles_per_row) * tile_h;

    for(int y = 0; y < tile_h; y++) {
        uint32_t dst_row_start = ((dst_y + y) * canvas_w + dst_x) * BPP;
        uint32_t src_row_start = ((src_y + y) * sheet_w + src_x) * BPP;
        
        uint8_t *dst_ptr = &canvas_buf[dst_row_start];
        uint8_t *src_ptr = &sheet_buf[src_row_start];
        
        memcpy(dst_ptr, src_ptr, tile_w * BPP);
    }
}

void sprite_free(sprite_asset_t* asset) {
    if (!asset) return;

    asset_node_t *node, *tmp;
    SLIST_FOREACH_SAFE(node, &cache_head, next, tmp) {
        if (node->asset == asset) {
            node->ref_count--;
            
            if (node->ref_count == 0) {
                ESP_LOGI(TAG, "Ref count 0. Evicting from cache: %s", node->name);
                
                SLIST_REMOVE(&cache_head, node, asset_node, next);
                
                heap_caps_free(asset->buffer);
                free(asset);
                free(node);
            }
            return;
        }
    }
    
    ESP_LOGW(TAG, "Asset freed that wasn't found in cache registry.");
    heap_caps_free(asset->buffer);
    free(asset);
}

static sprite_asset_t* sprite_load_to_psram(const char* lvgl_path)
{
    uint8_t *file_buf = NULL;
    size_t file_size = 0;
    uint32_t current_heap = esp_get_free_heap_size();
    uint32_t free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    if (!lvgl_fs_read_file(lvgl_path, &file_buf, &file_size)) {
        ESP_LOGE(TAG, "Failed to load sprite: %s %d %d", lvgl_path, current_heap, free_internal);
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

    sprite_asset_t *asset = malloc(sizeof(sprite_asset_t));
    if (!asset) {
        heap_caps_free(psram_buf);
        return NULL;
    }

    asset->buffer = psram_buf;
    lv_img_header_t *header = (lv_img_header_t *)psram_buf;
    asset->desc.header = *header;

    // Align data to 4 bytes
    uintptr_t data_ptr = (uintptr_t)psram_buf + sizeof(lv_img_header_t);
    data_ptr = (data_ptr + 3) & ~3;
    asset->desc.data = (const void*)data_ptr;
    asset->desc.data_size = file_size - (data_ptr - (uintptr_t)psram_buf);

    ESP_LOGI(TAG, "Loaded spritesheet %s (%dx%d CF=%d)",
             lvgl_path,
             asset->desc.header.w,
             asset->desc.header.h,
             asset->desc.header.cf);

    return asset;
}
