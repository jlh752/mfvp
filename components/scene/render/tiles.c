#include "stdint.h"
#include "lvgl.h"
#include "esp_heap_caps.h"

#include "../include/scene_internal.h"
#include "../include/scene_render.h"

static void render_background_canvas(int16_t* tile_count, int8_t* tile_dims);

void populate_tiles(){
    int16_t* tile_count = scene.scene_data.dimensions;
    int8_t* tile_dims = scene.scene_data.src_info.tile_dimensions;
    render_background_canvas(tile_count, tile_dims);

    for (int i = 0; i < scene.scene_data.fg_tile_count; i++) {
        int x = i % tile_count[0];
        int y = i / tile_count[0];
        int tile_idx = scene.scene_data.fg_tiles[i];
        if (tile_idx > 0) {
            lv_obj_t* t = sprite_create_tile(scene.fg_layer, scene.scene_tiles, 
                tile_dims[0], tile_dims[1], tile_idx - 1);
            lv_obj_set_pos(t, x * tile_dims[0], y * tile_dims[1]);
        }
    }
}

static void render_background_canvas(int16_t* tile_count, int8_t* tile_dims){
    scene.scene_tiles = sprite_get_asset(scene.scene_data.src_info.tile_src);

    uint16_t bg_w = tile_count[0] * tile_dims[0];
    uint16_t bg_h = tile_count[1] * tile_dims[1];
    size_t buffer_size = bg_w * bg_h * (sizeof(lv_color_t) + 1);//+1 for alpha
    if (scene.bg_canvas_buf == NULL) {
        scene.bg_canvas_buf = heap_caps_malloc(buffer_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }

    lv_canvas_set_buffer(scene.bg_canvas, scene.bg_canvas_buf,
        bg_w, bg_h,
        LV_IMG_CF_TRUE_COLOR_ALPHA);
    lv_obj_set_size(scene.bg_canvas, bg_w, bg_h);
    lv_canvas_fill_bg(scene.bg_canvas, lv_palette_main(LV_PALETTE_GREY), LV_OPA_COVER);

    for (int i = 0; i < scene.scene_data.bg_tile_count; i++) {
        int x = i % tile_count[0];
        int y = i / tile_count[0];
        int tile_idx = scene.scene_data.bg_tiles[i];

        if (tile_idx > 0) {
            canvas_blit_tile(
                scene.bg_canvas,
                scene.scene_tiles,
                tile_dims[0],
                tile_dims[1],
                tile_idx - 1,
                x * tile_dims[0],
                y * tile_dims[1]
            );
        }
    }
    lv_obj_invalidate(scene.bg_canvas);
}