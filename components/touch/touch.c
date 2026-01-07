#include "touch.h"
#include "driver/gpio.h"
#include "lvgl.h"
#include "stdbool.h"
#include "esp_log.h"
#include "esp_lcd_panel_io.h"
#include "event_bus.h"

#define TAG "touch"

#define DISPLAY_HOR_RES 480
#define DISPLAY_VER_RES 320

static esp_lcd_touch_handle_t touch_handle = NULL;

esp_err_t touch_init(touch_cfg_t cfg)
{
        ESP_LOGI(TAG, "Initializing XPT2046 touch");

    const esp_lcd_panel_io_spi_config_t tp_io_config = {
        .cs_gpio_num = cfg.cs_gpio,
        .dc_gpio_num = -1,
        .spi_mode = 0,
        .pclk_hz = 2 * 1000 * 1000,
        .trans_queue_depth = 3,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };

    esp_lcd_panel_io_handle_t tp_io_handle = NULL;
    ESP_ERROR_CHECK(
        esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST,
                                 &tp_io_config,
                                 &tp_io_handle)
    );

    const esp_lcd_touch_config_t tp_cfg = {
        .x_max = DISPLAY_VER_RES,
        .y_max = DISPLAY_HOR_RES,
        .rst_gpio_num = -1,
        .int_gpio_num = cfg.irq_gpio,
        .flags = {
            .swap_xy = 1,
            .mirror_x = 1,
            .mirror_y = 1,
        }
    };
    ESP_ERROR_CHECK(
        esp_lcd_touch_new_spi_xpt2046(tp_io_handle, &tp_cfg, &touch_handle)
    );

    ESP_LOGI(TAG, "Touch initialized successfully");

    return ESP_OK;
}
#define TOUCH_X_MIN 29
#define TOUCH_X_MAX 450
#define TOUCH_Y_MIN 23
#define TOUCH_Y_MAX 310

static int32_t map(int32_t x, int32_t in_min, int32_t in_max, int32_t out_min, int32_t out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

bool touch_read(touch_event_t *point, bool allow_event)
{
    uint16_t x[1];
    uint16_t y[1];
    uint16_t strength[1];
    uint8_t count = 0;

    esp_lcd_touch_read_data(touch_handle);

    bool pressed = esp_lcd_touch_get_coordinates(touch_handle, x, y, strength, &count, 1);
    if (pressed && count > 0) {
        int32_t cal_x = map(x[0], TOUCH_X_MIN, TOUCH_X_MAX, 0, DISPLAY_HOR_RES - 1);
        int32_t cal_y = map(y[0], TOUCH_Y_MIN, TOUCH_Y_MAX, 0, DISPLAY_VER_RES - 1);
        point->x = (lv_coord_t)LV_CLAMP(0, cal_x, DISPLAY_HOR_RES - 1);
        point->y = (lv_coord_t)LV_CLAMP(0, cal_y, DISPLAY_VER_RES - 1);
        point->pressed = true;

        if(allow_event){
            event_t e = {.type = EVENT_TYPE_TOUCH};
            e.data.touch.x = point->x;
            e.data.touch.y = point->y;
            e.data.touch.pressed = point->pressed;
            event_bus_post(&e);
        }
    } else {
        point->pressed = false;
    }

    return point->pressed;
}


esp_lcd_touch_handle_t touch_get_handle(void)
{
    return touch_handle;
}
