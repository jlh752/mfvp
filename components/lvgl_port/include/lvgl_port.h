#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"

extern SemaphoreHandle_t lvgl_mux;
esp_err_t lvgl_port_init(void);
void lvgl_port_task(void);