#pragma once
#include "stdint.h"
#include "../include/scene_types.h"

typedef enum {
    FX_INTERACT,
    FX_PING,
    FX_THROW
} fx_type_t;

typedef struct {
    fx_type_t type;
    int16_t x;
    int16_t y;
    ui_slot_t* ui;
    game_entity_t* ent;
} fx_msg_t;

void scene_fx_queue_init(void);
void scene_fx_enqueue(fx_msg_t *msg);
void scene_fx_process_queue(void);