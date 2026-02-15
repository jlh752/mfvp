#include "lvgl.h"
#include "esp_log.h"

#include "../../include/scene_internal.h"
#include "../../include/scene_types.h"
#include "../../include/scene_animations_cb.h"
#include "../../include/scene_render.h"

#define DURATION 500

typedef struct {
    int16_t x;
    int16_t y;
} interact_fx_msg_t;

static void play_interact_fx_async(void *p);

void play_interact_fx(int16_t x, int16_t y)
{
    interact_fx_msg_t *msg = lv_mem_alloc(sizeof(*msg));
    msg->x = x;
    msg->y = y;
    ESP_LOGI("INTERACT", "%d %d", x, y);
    lv_async_call(play_interact_fx_async, msg);
}

typedef struct {
    lv_obj_t *obj;
    lv_coord_t start_x;
    lv_coord_t start_y;
    lv_coord_t end_x;
    lv_coord_t end_y;
} bracket_anim_ctx_t;

static void bracket_anim_cb(void *var, int32_t v)
{
    bracket_anim_ctx_t *ctx = var;

    lv_coord_t new_x = ctx->start_x + ((ctx->end_x - ctx->start_x) * v) / 100;
    lv_coord_t new_y = ctx->start_y + ((ctx->end_y - ctx->start_y) * v) / 100;

    lv_obj_set_pos(ctx->obj, new_x, new_y);
}

static void bracket_anim_ready_cb(lv_anim_t *a)
{
    bracket_anim_ctx_t *ctx = a->var;
    lv_obj_del_async(ctx->obj);
    lv_mem_free(ctx);
}

static void play_interact_fx_async(void *p)
{
    interact_fx_msg_t *m = p;
    int16_t tile_x = m->x;
    int16_t tile_y = m->y;
    lv_mem_free(m);

    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];

    int16_t base_x = tile_x * tile_w;
    int16_t base_y = tile_y * tile_h;

    int16_t bracket_len = tile_w / 2;
    int16_t thickness = tile_w/6;
    int16_t offset = tile_w;//how far outside tile they start

    lv_color_t color = lv_palette_lighten(LV_PALETTE_CYAN, 2);

    for(int i = 0; i < 4; i++){
        lv_obj_t *bracket = lv_obj_create(scene.ui_layer);
        clear_styles(bracket);

        lv_obj_set_size(bracket, bracket_len, bracket_len);
        lv_obj_set_style_bg_opa(bracket, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(bracket, thickness, 0);
        lv_obj_set_style_border_color(bracket, color, 0);
        lv_obj_set_style_radius(bracket, 0, 0);
        lv_obj_clear_flag(bracket, LV_OBJ_FLAG_CLICKABLE);

        switch(i)
        {
            case 0:
                lv_obj_set_style_border_side(bracket, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT, 0);
                break;
            case 1:
                lv_obj_set_style_border_side(bracket, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_RIGHT, 0);
                break;
            case 2:
                lv_obj_set_style_border_side(bracket, LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_LEFT, 0);
                break;
            case 3:
                lv_obj_set_style_border_side(bracket, LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_RIGHT, 0);
                break;
        }

        bracket_anim_ctx_t *ctx = lv_mem_alloc(sizeof(*ctx));
        ctx->obj = bracket;

        //end pos
        switch(i)
        {
            case 0:
                ctx->end_x = base_x;
                ctx->end_y = base_y;
                break;
            case 1:
                ctx->end_x = base_x + tile_w - bracket_len;
                ctx->end_y = base_y;
                break;
            case 2:
                ctx->end_x = base_x;
                ctx->end_y = base_y + tile_h - bracket_len;
                break;
            case 3:
                ctx->end_x = base_x + tile_w - bracket_len;
                ctx->end_y = base_y + tile_h - bracket_len;
                break;
        }

        //start pos
        ctx->start_x = ctx->end_x;
        ctx->start_y = ctx->end_y;

        if(i == 0 || i == 2) ctx->start_x -= offset;
        if(i == 1 || i == 3) ctx->start_x += offset;
        if(i == 0 || i == 1) ctx->start_y -= offset;
        if(i == 2 || i == 3) ctx->start_y += offset;

        lv_obj_set_pos(bracket, ctx->start_x, ctx->start_y);

        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, ctx);
        lv_anim_set_time(&a, DURATION);
        lv_anim_set_values(&a, 0, 100);
        lv_anim_set_exec_cb(&a, bracket_anim_cb);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_set_ready_cb(&a, bracket_anim_ready_cb);
        lv_anim_start(&a);
    }
}