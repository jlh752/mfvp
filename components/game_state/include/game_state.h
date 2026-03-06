#pragma once

#include "stdint.h"
#include "stdbool.h"

typedef enum {
    GAME_STATE_BOOT,
    GAME_STATE_RUNNING,
    GAME_STATE_CUTSCENE,
    GAME_STATE_PAUSED,
    GAME_STATE_MENU
} game_state_t;

game_state_t game_state_get(void);
void game_state_set(game_state_t state);

int8_t get_current_scene();
void set_current_scene(int8_t index);

int8_t volume_get(void);
int8_t volume_set(int8_t volume);
bool muted_get(void);
int8_t muted_set(bool muted);