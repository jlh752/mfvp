#include "lvgl.h"
#include "sound.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"

#include "../include/scene_internal.h"

#define VOLUME_DISPLAY_TIME 2000

static lv_obj_t *volume_container = NULL;
static lv_obj_t *volume_bar = NULL;
static lv_obj_t *volume_label = NULL;

static lv_timer_t *volume_timer = NULL;

static void volume_fade_anim(void *obj, int32_t v){
    lv_obj_set_style_opa(obj, v, 0);
}

static void volume_start_fade(lv_timer_t *timer){
    lv_timer_pause(timer);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, volume_container);
    lv_anim_set_exec_cb(&a, volume_fade_anim);
    lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_time(&a, 400);
    lv_anim_start(&a);
}

void volume_indicator_init(){
    volume_container = lv_obj_create(scene.ui_layer);
    lv_obj_set_size(volume_container, 160, 50);
    lv_obj_align(volume_container, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_clear_flag(volume_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(volume_container, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_set_style_bg_opa(volume_container, LV_OPA_70, 0);
    lv_obj_set_style_radius(volume_container, 8, 0);

    volume_bar = lv_bar_create(volume_container);
    lv_obj_set_size(volume_bar, 120, 10);
    lv_obj_align(volume_bar, LV_ALIGN_CENTER, 0, 5);
    lv_bar_set_range(volume_bar, 0, MAX_VOLUME-1);

    volume_label = lv_label_create(volume_container);
    lv_obj_align(volume_label, LV_ALIGN_CENTER, 0, -10);

    lv_obj_add_flag(volume_container, LV_OBJ_FLAG_HIDDEN);

    volume_timer = lv_timer_create(volume_start_fade, VOLUME_DISPLAY_TIME, NULL);
    lv_timer_pause(volume_timer);
}

static int old_volume = -1;
static int volume = 0;

void volume_indicator_show(int new_volume){
    volume = new_volume;
}

//allows us to update only from within lvgl thread
void update_volume_status(){
    int current_vol = volume;
    if(current_vol != old_volume){
        if (!volume_container) return;

        char buf[16];
        snprintf(buf, sizeof(buf), "VOL %d", current_vol);

        lv_label_set_text(volume_label, buf);
        lv_bar_set_value(volume_bar, current_vol, LV_ANIM_ON);

        lv_obj_clear_flag(volume_container, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_opa(volume_container, LV_OPA_COVER, 0);

        lv_timer_resume(volume_timer);
        lv_timer_reset(volume_timer);
        old_volume = current_vol;
    }
}