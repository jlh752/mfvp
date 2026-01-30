#include "lvgl.h"
#include "esp_log.h"

#include "../../include/scene_internal.h"
#include "../../include/scene_types.h"
#include "../../include/scene_animations_cb.h"
#include "../../include/scene_render.h"

typedef struct {
    int16_t x;
    int16_t y;
} move_fx_msg_t;

static void play_move_fx_async(void *p);

void play_move_fx(int16_t x, int16_t y)
{
    move_fx_msg_t *msg = lv_mem_alloc(sizeof(*msg));
    msg->x = x;
    msg->y = y;

    lv_async_call(play_move_fx_async, msg);
}

static void play_move_fx_async(void *p)
{
    move_fx_msg_t *m = p;
    int16_t x = m->x, y = m->y;
    lv_mem_free(m);
    
    static uint32_t duration = 300;
    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
    
    lv_obj_t *fx = lv_obj_create(scene.fg_layer);
    clear_styles(fx);
    lv_obj_set_size(fx, tile_w, tile_h);
    lv_obj_set_pos(fx, x * tile_w, y * tile_h);
    
    lv_obj_set_style_bg_color(fx, lv_palette_main(LV_PALETTE_CYAN), 0);
    lv_obj_set_style_bg_opa(fx, LV_OPA_60, 0);
    lv_obj_set_style_border_width(fx, 2, 0);
    lv_obj_set_style_transform_pivot_x(fx, tile_w / 2, 0);
    lv_obj_set_style_transform_pivot_y(fx, tile_h / 2, 0);
    lv_obj_set_style_border_color(fx, lv_palette_lighten(LV_PALETTE_CYAN, 2), 0);
    lv_obj_set_style_radius(fx, LV_RADIUS_CIRCLE, 0); 
    lv_obj_clear_flag(fx, LV_OBJ_FLAG_CLICKABLE);

    lv_anim_t a_scale;
    lv_anim_init(&a_scale);
    lv_anim_set_var(&a_scale, fx);
    lv_anim_set_time(&a_scale, duration);
    lv_anim_set_values(&a_scale, 0, tile_w * 1.5 / 2);
    lv_anim_set_exec_cb(&a_scale, (lv_anim_exec_xcb_t)anim_scale_cb);
    lv_anim_set_path_cb(&a_scale, lv_anim_path_overshoot);
    lv_anim_set_ready_cb(&a_scale, anim_del_async_cb);
    lv_anim_start(&a_scale);

    lv_anim_t a_fade;
    lv_anim_init(&a_fade);
    lv_anim_set_var(&a_fade, fx);
    lv_anim_set_time(&a_fade, duration); 
    lv_anim_set_values(&a_fade, LV_OPA_60, LV_OPA_0);
    lv_anim_set_exec_cb(&a_fade, (lv_anim_exec_xcb_t)anim_opa_cb);
    lv_anim_set_path_cb(&a_fade, lv_anim_path_ease_in);
    lv_anim_start(&a_fade);
}
