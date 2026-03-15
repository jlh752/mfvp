#include "display.h"
#include "esp_log.h"
#include "esp_check.h"
#include "driver/gpio.h"
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_ili9488.h>
#include "lvgl.h"

#define DISPLAY_HOR_RES 480
#define DISPLAY_VER_RES 320
#define BUFFER_LINES 25

#define SPI_HOST SPI2_HOST

static const unsigned int DISPLAY_REFRESH_HZ = 40000000;
static const int DISPLAY_SPI_QUEUE_LEN = 10;

static const char *TAG = "display";

static esp_lcd_panel_handle_t lcd_handle;
static esp_lcd_panel_io_handle_t lcd_io_handle = NULL;

static const display_info_t display_info = {
    .hor_res = DISPLAY_HOR_RES,
    .ver_res = DISPLAY_VER_RES,
};

static const int DISPLAY_COMMAND_BITS = 8;
static const int DISPLAY_PARAMETER_BITS = 8;

static const lcd_rgb_element_order_t TFT_COLOR_MODE = COLOR_RGB_ELEMENT_ORDER_BGR;

esp_err_t display_init(display_cfg_t* cfg)
{
    const esp_lcd_panel_io_spi_config_t io_config = 
    {
        .cs_gpio_num = cfg->cs_gpio,
        .dc_gpio_num = cfg->dc_gpio,
        .spi_mode = 0,
        .pclk_hz = DISPLAY_REFRESH_HZ,
        .trans_queue_depth = DISPLAY_SPI_QUEUE_LEN,
        .lcd_cmd_bits = DISPLAY_COMMAND_BITS,
        .lcd_param_bits = DISPLAY_PARAMETER_BITS
    };

    ESP_RETURN_ON_ERROR(
        esp_lcd_new_panel_io_spi(
            (esp_lcd_spi_bus_handle_t)SPI_HOST,
            &io_config,
            &lcd_io_handle),
        TAG, "panel io failed"
    );
    
    const esp_lcd_panel_dev_config_t lcd_config = 
    {
        .reset_gpio_num = cfg->reset_gpio,
        .rgb_ele_order = TFT_COLOR_MODE,
        .bits_per_pixel = 18
    };

    const int buffer_size = BUFFER_LINES * DISPLAY_HOR_RES;
    ESP_RETURN_ON_ERROR(
        esp_lcd_new_panel_ili9488(
            lcd_io_handle,
            &lcd_config,
            buffer_size,
            &lcd_handle),
        TAG, "panel create failed"
    );
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(lcd_handle), TAG, "reset failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(lcd_handle), TAG, "init failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(lcd_handle, true), TAG, "on failed");

    ESP_LOGI(TAG, "Display initialized (%dx%d)",
             DISPLAY_HOR_RES, DISPLAY_VER_RES);

    return ESP_OK;
}

esp_lcd_panel_handle_t display_get_panel(void)
{
    return lcd_handle;
}

const display_info_t* display_get_info(void)
{
    return &display_info;
}