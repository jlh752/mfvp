#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

void create_layers();
void create_entity_layers();
void clear_styles(lv_obj_t* obj);
void assign_entity_to_layer(ui_slot_t* ui_slot, float y);

void start_transition_animation(bool fade_out);
bool should_run_graphics_update();
void scene_render_update(int32_t current_msec);
void populate_tiles();

ui_slot_t* find_entity_ui(int16_t instance_id);

void start_animation(ui_slot_t* u_slot, entity_animation_t animation, int16_t duration);
void play_move_fx(int16_t x, int16_t y);
void play_interact_fx(int16_t x, int16_t y);
void play_entity_broadcast_fx(ui_slot_t* ent_ui, game_entity_t* ent);
void play_entity_bin_fx(ui_slot_t* ent_ui, game_entity_t* ent, uint32_t travel_time, int16_t target_x, int16_t target_y);
bool start_throw_animation(ui_slot_t *ui, int16_t x, int16_t y, game_entity_t* target);

void init_heap_label();
void volume_indicator_init();
void volume_indicator_show(int new_volume);
void update_volume_status();
void splash_init();

#define UI_ASSET_COUNT 2
typedef enum {
    ASSET_0 = 0,
    ASSET_1 = 1,
    ASSET_SMILEY = 2
} ui_asset_t;
lv_obj_t* get_ui_asset(lv_obj_t* parent, ui_asset_t asset);