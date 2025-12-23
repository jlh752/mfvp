// event_bus.c
#include "game_state.h"
#include "esp_log.h"

static const char *TAG = "event_bus";
static game_state_t current_state = GAME_STATE_BOOT;

game_state_t game_state_get(void){
    return current_state;
}
void game_state_set(game_state_t state){
    current_state = state;
    ESP_LOGI(TAG, "State change: %d", state);
    switch(state){
        case GAME_STATE_BOOT:
            //
            break;
        case GAME_STATE_RUNNING:
            //unpaused event
            break;
        case GAME_STATE_PAUSED:
            //
            break;
        case GAME_STATE_MENU:
            //
            break;
    }
}