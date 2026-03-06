#include "game_state.h"
#include "esp_log.h"

static const char *TAG = "game_state";

typedef struct {
    game_state_t current_state;
    int8_t current_scene_index;
    int8_t volume;
    bool muted;
} _state;

static _state STATE = {
    .current_state = GAME_STATE_BOOT,
    .current_scene_index = 0,
    .muted = false,
    .volume = 3
};

game_state_t game_state_get(void){
    return STATE.current_state;
}

void game_state_set(game_state_t state){
    STATE.current_state = state;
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
        default:
            break;
    }
}

int8_t get_current_scene(){
    return STATE.current_scene_index;
}

void set_current_scene(int8_t index){
    STATE.current_scene_index = index;
    //todo fire scene change event
}

int8_t volume_get(void){
    return STATE.volume;
}
int8_t volume_set(int8_t volume){
    STATE.volume = volume;
}
bool muted_get(void){
    return STATE.muted;
}
int8_t muted_set(bool muted){
    STATE.muted = muted;
}