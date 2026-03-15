#pragma once

#include <stdint.h>
#include "esp_err.h"

typedef struct {
    bool allow_cravings;
} scene_params_t;

esp_err_t init_scene_manager(scene_params_t* cfg);
esp_err_t load_scene(int8_t index);
void transition_scene();