#include "lvgl_port.h"

#include "display.h"
#include "touch.h"

#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "lvgl.h"
#include "lvgl_fs.h"

#define TAG "lvgl_port"

#define LVGL_TICK_PERIOD_MS   5
#define LVGL_LINES_PER_BUF    25

static lv_disp_draw_buf_t draw_buf;
static lv_disp_drv_t disp_drv;
static lv_indev_drv_t indev_drv;

static lv_color_t *buf_1 = NULL;
static lv_color_t *buf_2 = NULL;

static esp_timer_handle_t tick_timer;
static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map);
static void lvgl_touch_cb(lv_indev_drv_t *drv, lv_indev_data_t *data);
static void lvgl_tick_cb(void *arg);

esp_err_t lvgl_port_init(void)
{
    ESP_LOGI(TAG, "Initializing LVGL");

    lv_init();

    lvgl_fs_register('S');

    const display_info_t *info = display_get_info();
    ESP_LOGI(TAG, "screeen h (%d) v %d", info->hor_res, info->ver_res);
    esp_lcd_panel_handle_t panel = display_get_panel();
    esp_lcd_panel_swap_xy(panel, true);
    esp_lcd_panel_mirror(panel, true, false);
    size_t buf_pixels = info->hor_res * LVGL_LINES_PER_BUF;

    ESP_LOGI(TAG, "Allocating LVGL buffers (%zu pixels)", buf_pixels);

    buf_1 = heap_caps_malloc(
        buf_pixels * sizeof(lv_color_t),
        MALLOC_CAP_DMA
    );
    buf_2 = heap_caps_malloc(
        buf_pixels * sizeof(lv_color_t),
        MALLOC_CAP_DMA
    );

    if (!buf_1 || !buf_2) {
        ESP_LOGE(TAG, "LVGL buffer allocation failed");
        return ESP_ERR_NO_MEM;
    }

    lv_disp_draw_buf_init(&draw_buf, buf_1, buf_2, buf_pixels);

    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = info->hor_res;
    disp_drv.ver_res = info->ver_res;
    disp_drv.flush_cb = lvgl_flush_cb;
    disp_drv.draw_buf = &draw_buf;
    disp_drv.user_data = panel;

    lv_disp_drv_register(&disp_drv);

    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = lvgl_touch_cb;
    lv_indev_drv_register(&indev_drv);

    const esp_timer_create_args_t timer_args = {
        .callback = lvgl_tick_cb,
        .name = "lvgl_tick"
    };

    ESP_ERROR_CHECK(
        esp_timer_create(&timer_args, &tick_timer)
    );

    ESP_ERROR_CHECK(
        esp_timer_start_periodic(
            tick_timer,
            LVGL_TICK_PERIOD_MS * 1000
        )
    );

    ESP_LOGI(TAG, "LVGL initialized successfully");
    return ESP_OK;
}

void lvgl_port_task(void)
{
    lv_timer_handler();
}

static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map)
{
    esp_lcd_panel_handle_t panel =
        (esp_lcd_panel_handle_t)drv->user_data;

    esp_lcd_panel_draw_bitmap(
        panel,
        area->x1,
        area->y1,
        area->x2 + 1,
        area->y2 + 1,
        color_map
    );

    lv_disp_flush_ready(drv);
}
#define TOUCH_X_MIN 29
#define TOUCH_X_MAX 450
#define TOUCH_Y_MIN 23
#define TOUCH_Y_MAX 310
static int32_t map(int32_t x, int32_t in_min, int32_t in_max, int32_t out_min, int32_t out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}
static void lvgl_touch_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    touch_event_t p;

    if (touch_read(&p) && p.pressed) {
        int32_t cal_x = map(p.x, TOUCH_X_MIN, TOUCH_X_MAX, 0, drv->disp->driver->hor_res);
        int32_t cal_y = map(p.y, TOUCH_Y_MIN, TOUCH_Y_MAX, 0, drv->disp->driver->ver_res);

        data->point.x = (lv_coord_t)LV_CLAMP(0, cal_x, drv->disp->driver->hor_res - 1);
        data->point.y = (lv_coord_t)LV_CLAMP(0, cal_y, drv->disp->driver->ver_res - 1);
        data->state = LV_INDEV_STATE_PR;
    } else {
        data->state = LV_INDEV_STATE_REL;
    }
}

static void lvgl_tick_cb(void *arg)
{
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}//450 310, 29/23