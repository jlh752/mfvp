#pragma once

#include <stdint.h>
#include "esp_err.h"

esp_err_t init_scene_manager();
esp_err_t load_scene(int8_t index);
void transition_scene();