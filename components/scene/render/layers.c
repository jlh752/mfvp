#include "lvgl.h"
#include "esp_log.h"
#include "display.h"
#include "../include/scene_internal.h"
#include "../include/scene_render.h"
#include "../include/scene_types.h"
#include "../include/scene_entities.h"

static lv_obj_t* create_layer(lv_obj_t* screen);

void create_layers(){
    lv_obj_t* screen = lv_scr_act();
    clear_styles(screen);

    lv_obj_set_size(screen, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);

    scene.bg_layer = create_layer(screen);
    scene.bg_canvas = lv_canvas_create(scene.bg_layer);
    lv_obj_add_flag(scene.bg_layer, LV_OBJ_FLAG_CLICKABLE);

    scene.entity_layer_holder = create_layer(screen);

    scene.game_objects = create_layer(screen);
    scene.fg_layer = create_layer(screen);
    scene.ui_layer = create_layer(screen);
    
    scene.transition_layer = create_layer(screen);
    lv_obj_set_style_bg_color(scene.transition_layer, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scene.transition_layer, 0, 0);
}

void create_entity_layers(){
    int tile_h = scene.scene_data.src_info.tile_dimensions[1];
    if (tile_h <= 0)
        return;

    size_t visible_rows = (LV_VER_RES + tile_h - 1) / tile_h;
    
    if (scene.entities_layers) {
        for (size_t i = 0; i < scene.entity_layer_count; i++) {
            if (scene.entities_layers[i]) {
                lv_obj_del(scene.entities_layers[i]);
            }
        }
        free(scene.entities_layers);
        scene.entities_layers = NULL;
    }
    scene.entity_layer_count = visible_rows;
    scene.entities_layers = calloc(visible_rows, sizeof(lv_obj_t*));

    if (!scene.entities_layers) {
        scene.entity_layer_count = 0;
        return;
    }

    for (size_t row = 0; row < visible_rows; row++) {
        scene.entities_layers[row] = create_layer(scene.entity_layer_holder);
        lv_obj_move_to_index(scene.entities_layers[row], row);
    }
}

static lv_obj_t* create_layer(lv_obj_t* screen){
    lv_obj_t* layer = lv_obj_create(screen);
    clear_styles(layer);
    lv_obj_set_size(layer, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_flag(layer, LV_OBJ_FLAG_IGNORE_LAYOUT);
    return layer;
}

#define CLAMP(x, low, high) (((x) > (high)) ? (high) : (((x) < (low)) ? (low) : (x)))
void assign_entity_to_layer(ui_slot_t* ui_slot, float y){
    int row = y / scene.scene_data.src_info.tile_dimensions[1];
    row = CLAMP(row, 0, scene.entity_layer_count - 1);
    if(row != ui_slot->current_row || ui_slot->graphics_obj->parent != scene.entities_layers[row]){
        ui_slot->current_row = row;
        lv_obj_set_parent(ui_slot->graphics_obj, scene.entities_layers[row]);
    }
    game_entity_t* ent = find_entity(ui_slot->instance_id);
    if(ent){
        ent->dirty_y = false;
    }
}