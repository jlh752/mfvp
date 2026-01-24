#include "lvgl.h"

void clear_styles(lv_obj_t* obj){
    //lv_obj_remove_style_all(obj);
    lv_obj_set_style_bg_opa(obj,0,0);
    lv_obj_set_style_pad_left(obj,0,0);
    lv_obj_set_style_pad_right(obj,0,0);
    lv_obj_set_style_pad_top(obj,0,0);
    lv_obj_set_style_pad_bottom(obj,0,0);
    lv_obj_set_style_border_width(obj,0,0);
    lv_obj_set_style_outline_width(obj,0,0);
}