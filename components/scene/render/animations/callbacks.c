#include "stdint.h"
#include "lvgl.h"

void anim_opa_cb(void * var, int32_t v)
{
    lv_obj_set_style_bg_opa((lv_obj_t *)var, (lv_opa_t)v, LV_PART_MAIN);
    lv_obj_set_style_border_opa((lv_obj_t *)var, (lv_opa_t)v, LV_PART_MAIN);
}

void anim_scale_cb(void * var, int32_t v)
{
    lv_obj_set_style_transform_width((lv_obj_t *)var, v, LV_PART_MAIN);
    lv_obj_set_style_transform_height((lv_obj_t *)var, v, LV_PART_MAIN);
}

void anim_recolor_flash_cb(void *var, int32_t v)
{
    lv_obj_set_style_img_recolor_opa(var, v, LV_PART_MAIN);
}

void anim_shake_cb(void *var, int32_t v)
{
    lv_obj_t *obj = var;
    lv_coord_t x = lv_obj_get_x(obj);
    lv_coord_t y = lv_obj_get_y(obj);
    lv_obj_set_pos(obj, x + v, y);
}

void anim_del_async_cb(lv_anim_t *a)
{
    lv_obj_t *obj = (lv_obj_t *)a->var;
    lv_obj_del_async(obj);
}