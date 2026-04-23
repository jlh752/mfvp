#include "game_state.h"
#include "storage.h"
#include "esp_log.h"
#include "esp_err.h"
#include "lvgl_fs.h"
#include "cbor.h"
#include "esp_heap_caps.h"

static const char *TAG = "game_state";

#define SAVE_FILE "S:/save.bin"
#define EXPECTED_SAVE_FILE_BYTES 256

static game_state_file_t STATE = {
    .current_state = GAME_STATE_BOOT,
    .current_scene_index = 0
};

static void save_game_state();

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
    save_game_state();
}

static void save_game_state(){
    uint8_t buffer[EXPECTED_SAVE_FILE_BYTES];
    CborEncoder encoder, mapEncoder;
    
    cbor_encoder_init(&encoder, buffer, sizeof(buffer), 0);
    cbor_encoder_create_map(&encoder, &mapEncoder, CborIndefiniteLength);

    cbor_encode_text_stringz(&mapEncoder, "current_scene_index");
    cbor_encode_int(&mapEncoder, (int64_t)STATE.current_scene_index);

    cbor_encode_text_stringz(&mapEncoder, "current_state");
    cbor_encode_int(&mapEncoder, (int64_t)STATE.current_state);

    cbor_encoder_close_container(&encoder, &mapEncoder);

    size_t length = cbor_encoder_get_buffer_size(&encoder, buffer);
    if(length > 0){
        lvgl_fs_write_file(SAVE_FILE, buffer, length);
    }
}

void load_game_state(){
     memset(&STATE, 0, sizeof(game_state_file_t));

    uint8_t *cbor_buf = NULL;
    size_t cbor_size = 0;
    if (!lvgl_fs_read_file(SAVE_FILE, &cbor_buf, &cbor_size)){
        ESP_LOGE(TAG, "load_game_state fail");
        return;
    }

    CborParser parser;
    CborValue it;
    if (cbor_parser_init(cbor_buf, cbor_size, 0, &parser, &it) != CborNoError) {
        ESP_LOGE(TAG, "cbor_parser_init fail");
        free(cbor_buf);
        return;
    }

    CborValue val;
    if (cbor_value_map_find_value(&it, "current_scene_index", &val) == CborNoError && cbor_value_is_integer(&val)) {
        int scene_ind;
        cbor_value_get_int(&val, &scene_ind);
        STATE.current_scene_index = scene_ind;
    }
    
    free(cbor_buf); 
}