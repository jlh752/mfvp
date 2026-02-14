#include "stdint.h"
#include "lvgl.h"
#include "esp_log.h"

#include "../../include/scene_entities.h"
#include "../../include/scene_internal.h"
#include "../../include/scene_types.h"
#include "../../include/scene_pathfinding.h"

static const int32_t ANIM_PROPORTION_MAX = 1000;
static void throw_anim_exec_cb(void *var, int32_t v);
static void throw_anim_ready_cb(lv_anim_t *a);

bool start_throw_animation(game_entity_t *item, ui_slot_t *ui, game_entity_t *owner)
{
    scene_definition_t *s = &scene.scene_data;

    int16_t tx, ty;
    if (!find_nearby_walkable_tile(owner, 2, 3, &tx, &ty))
        return false;
        
    int16_t end_x = tx * s->src_info.tile_dimensions[0];
    int16_t end_y = ty * s->src_info.tile_dimensions[1];

    throw_anim_ctx_t *ctx = lv_mem_alloc(sizeof(*ctx));
    if (!ctx) return false;

    ctx->obj = ui->graphics_obj;
    ctx->start_x = lv_obj_get_x(ui->graphics_obj);
    ctx->start_y = lv_obj_get_y(ui->graphics_obj);
    ctx->end_x = end_x;
    ctx->end_y = end_y;

    ui->is_animating_pos = true;

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, ctx);
    lv_anim_set_exec_cb(&a, throw_anim_exec_cb);
    lv_anim_set_ready_cb(&a, throw_anim_ready_cb);
    lv_anim_set_user_data(&a, ui);
    lv_anim_set_values(&a, 0, ANIM_PROPORTION_MAX);
    lv_anim_set_time(&a, 500);
    lv_anim_set_path_cb(&a, lv_anim_path_linear);
    lv_anim_start(&a);
    return true;
}

static void throw_anim_exec_cb(void *var, int32_t v)
{
    throw_anim_ctx_t *ctx = (throw_anim_ctx_t *)var;

    float t = (float)v / ANIM_PROPORTION_MAX;

    int16_t x = ctx->start_x +
        (int16_t)((ctx->end_x - ctx->start_x) * t);

    int16_t y = ctx->start_y +
        (int16_t)((ctx->end_y - ctx->start_y) * t);

    //simple arc
    float arc = 1.0f - (2.0f * t - 1.0f) * (2.0f * t - 1.0f);
    y -= (int16_t)(arc * 12);

    lv_obj_set_pos(ctx->obj, x, y);
}

static void throw_anim_ready_cb(lv_anim_t *a)
{
    throw_anim_ctx_t *ctx = a->var;
    ui_slot_t * ui = (ui_slot_t *)a->user_data;
    game_entity_t *ent = find_entity(ui->instance_id);

    if (ent) {
        ent->x = ctx->end_x;
        ent->y = ctx->end_y;
    }

    ui->is_animating_pos = false;

    lv_mem_free(ctx);
}