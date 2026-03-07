#include "lvgl.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"

#include "../include/scene_internal.h"

static lv_obj_t* heap_label;
static lv_timer_t* heap_timer;
static uint32_t last_heap = 0;

static void heap_update_timer_cb(lv_timer_t * timer);

void init_heap_label(){
    heap_label = lv_label_create(scene.ui_layer);
    lv_obj_set_align(heap_label, LV_ALIGN_TOP_MID);
    lv_obj_set_pos(heap_label, 0, 0); 
    
    lv_obj_set_style_text_color(heap_label, lv_color_hex(0x00FF00), 0);
    lv_obj_set_style_bg_color(heap_label, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(heap_label, LV_OPA_50, 0);
    lv_obj_set_style_pad_all(heap_label, 2, 0);

    heap_timer = lv_timer_create(heap_update_timer_cb, 500, NULL);
}

static void heap_update_timer_cb(lv_timer_t * timer) {
    uint32_t current_heap = esp_get_free_heap_size();
    uint32_t free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    
    if (current_heap < last_heap) {
        lv_obj_set_style_text_color(heap_label, lv_palette_main(LV_PALETTE_RED), 0);
    } else {
        lv_obj_set_style_text_color(heap_label, lv_palette_main(LV_PALETTE_GREEN), 0);
    }
    
    last_heap = current_heap;
    lv_label_set_text_fmt(heap_label, "Heap: %lu KB | I: %lu KB, Hap: %d",
        current_heap / 1024, free_internal / 1024, scene.debug_haptic_id);
}