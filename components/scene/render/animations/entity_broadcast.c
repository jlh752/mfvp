#include "lvgl.h"

#include "esp_log.h"
#include "../../include/scene_internal.h"
#include "../../include/scene_types.h"
#include "../../include/scene_entities.h"
#include "../../include/scene_render.h"
#include "../../include/scene_animations_cb.h"

static void entity_broadcast_fx_finished_cb(lv_anim_t * a) {
    ui_slot_t * slot = (ui_slot_t *)a->user_data;
    if (slot->graphics_obj) {
        game_entity_t* ent = find_entity(slot->instance_id);
        ent->dirty_y = true;
        assign_entity_to_layer(slot, ent->y);
    }
    slot->is_animating_pos = false;
}

void play_entity_broadcast_fx(ui_slot_t* ent_ui, game_entity_t* ent) {
    if (!ent || !ent_ui->graphics_obj) return;

    static uint32_t hold_time = 800;
    static uint32_t move_time = 600;

    ent_ui->is_animating_pos = true;
    lv_obj_t* obj = ent_ui->graphics_obj;

    lv_obj_set_parent(obj, scene.ui_layer);

    int16_t w = ent->def->src_info.tile_dimensions[0];
    int16_t h = ent->def->src_info.tile_dimensions[1];

    int16_t start_x = (LV_HOR_RES / 2) - (w / 2);
    int16_t start_y = (LV_VER_RES / 2) - (h / 2);

    lv_obj_t* card = lv_obj_create(scene.ui_layer);
    lv_obj_set_size(card, LV_HOR_RES/4, 1.4*LV_HOR_RES/4);
    lv_obj_center(card);
    lv_obj_set_style_bg_color(card, lv_color_white(), 0);
    lv_obj_set_style_radius(card, 8, 0);
    lv_obj_set_style_border_width(card, 4, 0);
    lv_obj_set_style_border_color(card, lv_palette_main(LV_PALETTE_BLUE_GREY), 0);
    lv_obj_set_style_shadow_width(card, 20, 0);
    lv_obj_set_style_shadow_opa(card, LV_OPA_40, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* label = lv_label_create(card);
    lv_label_set_text(label, ent->def->name);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_20, 0);
    lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -10);

    lv_obj_set_size(obj, w, h);
    lv_obj_set_pos(obj, start_x, start_y);
    lv_obj_move_foreground(obj);
    
    lv_anim_t a_card;
    lv_anim_init(&a_card);
    lv_anim_set_var(&a_card, card);
    lv_anim_set_delay(&a_card, hold_time);
    lv_anim_set_time(&a_card, 400);
    lv_anim_set_values(&a_card, LV_OPA_COVER, 0);
    lv_anim_set_exec_cb(&a_card, (lv_anim_exec_xcb_t)anim_opa_cb);
    lv_anim_set_ready_cb(&a_card, lv_obj_del_anim_ready_cb);
    lv_anim_start(&a_card);

    lv_anim_t a_x, a_y;
    lv_anim_init(&a_x);
    lv_anim_set_var(&a_x, obj);
    lv_anim_set_delay(&a_x, hold_time + 200);
    lv_anim_set_time(&a_x, move_time);
    lv_anim_set_values(&a_x, start_x, (int32_t)ent->x);
    lv_anim_set_exec_cb(&a_x, (lv_anim_exec_xcb_t)lv_obj_set_x);
    lv_anim_set_path_cb(&a_x, lv_anim_path_ease_in_out);
    lv_anim_start(&a_x);

    lv_anim_init(&a_y);
    lv_anim_set_var(&a_y, obj);
    lv_anim_set_user_data(&a_y, ent_ui);
    lv_anim_set_delay(&a_y, hold_time + 200);
    lv_anim_set_time(&a_y, move_time);
    lv_anim_set_values(&a_y, start_y, (int32_t)ent->y);
    lv_anim_set_exec_cb(&a_y, (lv_anim_exec_xcb_t)lv_obj_set_y);
    lv_anim_set_path_cb(&a_y, lv_anim_path_ease_in_out);
    lv_anim_set_ready_cb(&a_y, entity_broadcast_fx_finished_cb);
    lv_anim_start(&a_y);
}