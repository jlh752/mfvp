#pragma once

#include "event_bus.h"
#include <stdbool.h>

typedef struct {
    bool paused;

    bool has_deferred_nfc;
    event_t deferred_nfc;

} ui_listener_ctx_t;

const event_listener_t *ui_listener_create(ui_listener_ctx_t *ctx);