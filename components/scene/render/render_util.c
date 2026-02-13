#include "lvgl.h"
#include "game_state.h"
#include "../include/scene_internal.h"
#include "../include/scene_types.h"
#include "../include/scene_render.h"

void clear_styles(lv_obj_t* obj){
    lv_obj_set_style_bg_opa(obj,0,0);
    lv_obj_set_style_pad_left(obj,0,0);
    lv_obj_set_style_pad_right(obj,0,0);
    lv_obj_set_style_pad_top(obj,0,0);
    lv_obj_set_style_pad_bottom(obj,0,0);
    lv_obj_set_style_border_width(obj,0,0);
    lv_obj_set_style_outline_width(obj,0,0);
}

ui_slot_t* find_entity_ui(int16_t instance_id){
    for (size_t i = 0; i < MAX_ENTITIES; i++) {
        if(scene.ui_registry[i].instance_id == instance_id){
            return &scene.ui_registry[i];
        }
    }
    return NULL;
}

bool should_run_graphics_update(){
    return scene.scene_state != SCENE_STATE_TRANSITION 
          && (game_state_get() == GAME_STATE_RUNNING || game_state_get() == GAME_STATE_CUTSCENE);
}

static sprite_asset_t* assets = NULL;
lv_obj_t* get_ui_asset(lv_obj_t* parent, ui_asset_t asset){
    if(assets == NULL){
        assets = sprite_get_asset(scene.manifest.ui_src_info.tile_src);
    }

    return sprite_create_tile(parent, assets,
        scene.manifest.ui_src_info.tile_dimensions[0],
        scene.manifest.ui_src_info.tile_dimensions[1],
        asset);
}