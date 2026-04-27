#include "lvgl.h"
#include "sound.h"
#include "display.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

#include "../include/scene_internal.h"
#include "../include/scene_render.h"

#define SPLASH_DISPLAY_TIME 2000

static lv_obj_t *splash_container = NULL;
static lv_obj_t *splash_label = NULL;

static lv_timer_t *splash_timer = NULL;

static void splash_fade_anim(void *obj, int32_t v){
    lv_obj_set_style_opa(obj, v, 0);
}

static void anim_ready_cb(lv_anim_t * a) {
    lv_obj_del(splash_container);
    splash_container = NULL;
}

static void splash_start_fade(lv_timer_t *timer){
    lv_timer_pause(timer);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, splash_container);
    lv_anim_set_exec_cb(&a, splash_fade_anim);
    lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_time(&a, SPLASH_DISPLAY_TIME);
    lv_anim_set_ready_cb(&a, anim_ready_cb);
    lv_anim_start(&a);
}

void splash_init(){
    const display_info_t *info = display_get_info();

    splash_container = lv_obj_create(scene.ui_layer);
    lv_obj_set_size(splash_container, info->hor_res, info->ver_res);
    lv_obj_clear_flag(splash_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(splash_container, LV_OBJ_FLAG_CLICKABLE);
    clear_styles(splash_container);
    lv_obj_set_style_bg_opa(splash_container, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(splash_container, lv_color_black(), 0);

    splash_timer = lv_timer_create(splash_start_fade, 0, NULL);
    lv_timer_resume(splash_timer);
    lv_timer_reset(splash_timer);
}