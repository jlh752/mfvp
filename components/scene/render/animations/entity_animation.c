#include "stdint.h"
#include "lvgl.h"

#include "../../include/scene_internal.h"
#include "../../include/scene_types.h"
#include "../../include/scene_animations_cb.h"

static const char *TAG = "scene_animation";

static void pulse_anim(lv_anim_t* a, ui_slot_t *u_slot, int16_t duration);

void start_animation(ui_slot_t* u_slot, entity_animation_t animation, int16_t duration){//0 = infinite
    if (!u_slot || !u_slot->graphics_obj)
        return;
        
    lv_anim_del(u_slot->graphics_obj, NULL);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, u_slot->graphics_obj);
    uint32_t repeat_count = (duration == 0) ? LV_ANIM_REPEAT_INFINITE : 1;
    lv_anim_set_repeat_count(&a, repeat_count);

    switch(animation) {
        case ANIMATION_PULSE:
            pulse_anim(&a, u_slot, duration);
            break;
        case ANIMATION_SHAKE:
            
            break;
        default:
            lv_anim_del(u_slot->graphics_obj, NULL);
            lv_obj_set_style_img_recolor_opa(u_slot->graphics_obj, 0, LV_PART_MAIN);
            break;
    }
}

static void pulse_anim(lv_anim_t* a, ui_slot_t *u_slot, int16_t duration)
{
    if (!u_slot || !u_slot->graphics_obj)
        return;

    if (duration <= 0)
        duration = 120;

    lv_obj_set_style_img_recolor(u_slot->graphics_obj, lv_color_hex(0xFF0000), LV_PART_MAIN);

    lv_anim_set_exec_cb(a, anim_recolor_flash_cb);
    lv_anim_set_values(a, 0, 180);
    lv_anim_set_time(a, duration);
    lv_anim_set_playback_time(a, duration);
    lv_anim_set_path_cb(a, lv_anim_path_ease_out);
    lv_anim_start(a);
}