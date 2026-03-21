#include "stdint.h"
#include "lvgl.h"
#include "esp_log.h"

#include "../../include/scene_fx.h"
#include "../../include/scene_entities.h"
#include "../../include/scene_internal.h"
#include "../../include/scene_types.h"
#include "../../include/scene_pathfinding.h"

static const int32_t ANIM_PROPORTION_MAX = 1000;
static void throw_anim_exec_cb(void *var, int32_t v);
static void throw_anim_ready_cb(lv_anim_t *a);

void start_throw_animation(ui_slot_t *ui, int16_t x, int16_t y, game_entity_t* target){
    throw_anim_ctx_t *ctx = lv_mem_alloc(sizeof(*ctx));
    if (!ctx) return;

    ctx->obj = ui->graphics_obj;
    ctx->start_x = lv_obj_get_x(ui->graphics_obj);
    ctx->start_y = lv_obj_get_y(ui->graphics_obj);
    ctx->target = target;
    if(target == NULL){
        ctx->end_x = x * scene.scene_data.src_info.tile_dimensions[0];
        ctx->end_y = y * scene.scene_data.src_info.tile_dimensions[1];
    }else{
        //store these incase the target despawns for some reason
        ctx->end_x = target->x;
        ctx->end_y = target->y;
    }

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
}

static void throw_anim_exec_cb(void *var, int32_t v)
{
    throw_anim_ctx_t *ctx = (throw_anim_ctx_t *)var;

    float t = (float)v / ANIM_PROPORTION_MAX;

    int16_t end_x, end_y;
    if(ctx->target != NULL) {
        end_x = ctx->target->x;
        end_y = ctx->target->y;
        if(!ctx->target->active) {
            ctx->target = NULL;
        }
    } else {
        end_x = ctx->end_x;
        end_y = ctx->end_y;
    }

    int16_t x = ctx->start_x + (int16_t)((end_x - ctx->start_x) * t);

    int16_t y = ctx->start_y + (int16_t)((end_y - ctx->start_y) * t);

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
        int16_t end_x, end_y;
        if(ctx->target != NULL && ctx->target->active) {
            end_x = ctx->target->x;
            end_y = ctx->target->y;
            if(ctx->target->hold.phase == HOLD_PHASE_NONE){
                cancel_entity_path(ctx->target);//require cancel path so target will register picking it up
                ctx->target->hold.phase = HOLD_PHASE_PATH_TO_TARGET;
                ctx->target->hold.target_instance_id = ent->instance_id;
                try_play_sound(ctx->target, SOUND_THANK);
                event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 86, .data.haptic.effect2 = 87 };
                event_bus_post(&haptic_ev);
                event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_FIRE };
                event_bus_post(&led_ev);
                ent->is_held = false;
            }
        } else {
            end_x = ctx->end_x;
            end_y = ctx->end_y;

        }
        ent->x = end_x;
        ent->y = end_y;
    }

    try_play_sound(ent, SOUND_HIT);
    event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 3 };
    event_bus_post(&haptic_ev);
    ui->is_animating_pos = false;

    lv_mem_free(ctx);
}