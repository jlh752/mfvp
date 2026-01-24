#include "lvgl.h"
#include "../include/scene_internal.h"
#include "../include/scene_render.h"

#define DISPLAY_HOR_RES 480
#define DISPLAY_VER_RES 320

static lv_obj_t* create_layer(lv_obj_t* screen);

void create_layers(){
    lv_obj_t* screen = lv_scr_act();
    clear_styles(screen);
    lv_obj_set_size(screen, DISPLAY_HOR_RES, DISPLAY_VER_RES);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);

    scene.bg_layer = create_layer(screen);
    scene.bg_canvas = lv_canvas_create(scene.bg_layer);
    lv_obj_add_flag(scene.bg_layer, LV_OBJ_FLAG_CLICKABLE);

    scene.entities_back_layer = create_layer(screen);
    scene.entities_layer = create_layer(screen);
    scene.entities_front_layer = create_layer(screen);
    scene.game_objects = create_layer(screen);
    scene.fg_layer = create_layer(screen);
    scene.ui_layer = create_layer(screen);
    
    scene.transition_layer = create_layer(screen);
    lv_obj_set_style_bg_color(scene.transition_layer, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scene.transition_layer, 0, 0);
}

static lv_obj_t* create_layer(lv_obj_t* screen){
    lv_obj_t* layer = lv_obj_create(screen);
    clear_styles(layer);
    lv_obj_set_size(layer, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_GESTURE_BUBBLE);
    return layer;
}