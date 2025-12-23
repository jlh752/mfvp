#pragma once

typedef enum {
    GAME_STATE_BOOT,
    GAME_STATE_RUNNING,
    GAME_STATE_PAUSED,
    GAME_STATE_MENU,
} game_state_t;

game_state_t game_state_get(void);
void game_state_set(game_state_t state);