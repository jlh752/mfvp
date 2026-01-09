#pragma once

#include "manifest_file.h"
#include "scene_file.h"
#include "esp_err.h"
#include "stdint.h"

#define INVALID_ID -1

esp_err_t manifest_load(const char* path, manifest_data_t* manifest);
void manifest_free(manifest_data_t *m);

esp_err_t scene_load(const char* path, scene_definition_t* scene, manifest_data_t* manifest);
void scene_free(scene_definition_t *m);