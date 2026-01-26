#include "stdbool.h"
#include "lvgl.h"
#include "stdint.h"

#include "game_state.h"
#include "../../include/scene.h"
#include "../../include/scene_internal.h"
#include "../../include/scene_animations_cb.h"

#define TRANSITION_TIME_MS 500

static void transition_finished_callback();
static void transition_midway_callback(lv_anim_t* a);



void start_transition_animation(bool fade_out){
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, scene.transition_layer);
    lv_anim_set_time(&a, TRANSITION_TIME_MS);
    lv_obj_move_foreground(scene.transition_layer);

    lv_obj_clear_flag(scene.transition_layer, LV_OBJ_FLAG_HIDDEN);
    if (fade_out) {
        lv_anim_set_values(&a, 0, 255);
        lv_anim_set_ready_cb(&a, transition_midway_callback); 
    } else {
        lv_anim_set_values(&a, 255, 0);
        lv_anim_set_ready_cb(&a, transition_finished_callback); 
    }
    
    lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)anim_opa_cb);
    lv_anim_start(&a);
}

static void transition_midway_callback(lv_anim_t* a){
    transition_scene();
    start_transition_animation(false);
}

static void transition_finished_callback(){
    scene.scene_state = SCENE_STATE_REGULAR;
    lv_obj_add_flag(scene.transition_layer, LV_OBJ_FLAG_HIDDEN);
    game_state_set(GAME_STATE_RUNNING);//reenable interactions
}
