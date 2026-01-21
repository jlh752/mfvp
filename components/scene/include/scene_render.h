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
void entity_update_graphics(game_entity_t* ent, ui_slot_t* ent_ui, uint32_t current_msec);
void populate_environment_graphics();
void create_ui_for_entity(int slot_idx, game_entity_t* entity);
ui_slot_t* find_entity_ui(int16_t instance_id);
void play_move_fx(int16_t x, int16_t y);
void start_throw_animation(game_entity_t *item, ui_slot_t *ui, game_entity_t *owner);