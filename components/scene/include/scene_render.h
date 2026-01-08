#pragma once

#include <stdbool.h>
#include "lvgl.h"

void scene_render_init();

void start_transition_animation(bool fade_out);
void scene_render_populate(void);
void scene_render_clear(void);

void scene_render_start_transition(bool fade_out);
void update_z_order(void);

void scene_render_entity_graphics(game_entity_t *ent, uint32_t current_msec);
lv_obj_t* entity_init_graphics(game_entity_t* ent);
void entity_update_graphics(game_entity_t* ent, lv_obj_t* graphics_obj, uint32_t current_msec);
void populate_graphics();
void create_ui_for_entity(int slot_idx, game_entity_t* entity);
void play_move_fx(int16_t x, int16_t y);