#include "hw_i2c.h"
#include "driver/i2c_master.h"
#include "esp_log.h"

static const char *TAG = "hw_i2c";

static i2c_master_bus_handle_t i2c_bus_handle = NULL;

i2c_master_bus_handle_t hw_i2c_init(i2c_cfg_t cfg) {
    if (i2c_bus_handle != NULL) return i2c_bus_handle;

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = cfg.port,
        .sda_io_num = cfg.sda_gpio,
        .scl_io_num = cfg.scl_gpio,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &i2c_bus_handle));
    return i2c_bus_handle;
}