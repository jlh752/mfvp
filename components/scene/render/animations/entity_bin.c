#include "lvgl.h"
#include "esp_log.h"

#include "../../include/scene_internal.h"
#include "../../include/scene_types.h"
#include "../../include/scene_entities.h"
#include "../../include/scene_render.h"
#include "../../include/scene_animations_cb.h"

static void entity_bin_fx_finished_cb(lv_anim_t * a) {
    ui_slot_t * slot = (ui_slot_t *)a->user_data;
    slot->is_animating_pos = false;
    if (slot->graphics_obj) {
        int16_t ent_ind = find_entity_index(slot->instance_id);
        destroy_entity_fully(ent_ind);
    }
}

void play_entity_bin_fx(ui_slot_t* ent_ui, game_entity_t* ent, uint32_t travel_time,
    int16_t target_x, int16_t target_y) {
    if (!ent || !ent_ui->graphics_obj) return;

    ent_ui->is_animating_pos = true;
    lv_obj_t* obj = ent_ui->graphics_obj;
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);

    lv_anim_t a_x, a_y;
    lv_anim_init(&a_x);
    lv_anim_set_var(&a_x, obj);
    lv_anim_set_time(&a_x, travel_time);
    lv_anim_set_values(&a_x, ent->x, (int32_t)target_x);
    lv_anim_set_exec_cb(&a_x, (lv_anim_exec_xcb_t)lv_obj_set_x);
    lv_anim_set_path_cb(&a_x, lv_anim_path_ease_in_out);
    lv_anim_start(&a_x);

    lv_anim_init(&a_y);
    lv_anim_set_var(&a_y, obj);
    lv_anim_set_user_data(&a_y, ent_ui);
    lv_anim_set_time(&a_y, travel_time);
    lv_anim_set_values(&a_y, ent->y, (int32_t)target_y);
    lv_anim_set_exec_cb(&a_y, (lv_anim_exec_xcb_t)lv_obj_set_y);
    lv_anim_set_path_cb(&a_y, lv_anim_path_ease_in_out);
    lv_anim_set_ready_cb(&a_y, entity_bin_fx_finished_cb);
    lv_anim_start(&a_y);
}