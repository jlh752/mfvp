#include "hw_i2c.h"
#include "driver/i2c_master.h"
#include "esp_log.h"

static const char *TAG = "hw_i2c";

static i2c_master_bus_handle_t i2c_bus_handle = NULL;

static void reset_i2c_bus(i2c_cfg_t* cfg);

i2c_master_bus_handle_t hw_i2c_init(i2c_cfg_t* cfg) {
    if (i2c_bus_handle != NULL) return i2c_bus_handle;

    reset_i2c_bus(cfg);

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = cfg->port,
        .sda_io_num = cfg->sda_gpio,
        .scl_io_num = cfg->scl_gpio,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &i2c_bus_handle));

    ESP_LOGI(TAG, "Starting I2C scan...");
    uint8_t devices_found = 0;

    for (uint8_t i = 1; i < 127; i++) {
        // Attempt to see if the device exists at address 'i'
        esp_err_t ret = i2c_master_probe(i2c_bus_handle, i, 100); 

        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "Found device at address: 0x%02X", i);
            devices_found++;
        } else if (ret == ESP_ERR_TIMEOUT) {
            ESP_LOGW(TAG, "Timeout at address: 0x%02X", i);
        }
    }

    if (devices_found == 0) {
        ESP_LOGW(TAG, "No I2C devices found. Check your wiring and pull-ups!");
    } else {
        ESP_LOGI(TAG, "Scan complete. Found %d device(s).", devices_found);
    }
    return i2c_bus_handle;
}

static void reset_i2c_bus(i2c_cfg_t* cfg){
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << cfg->sda_gpio) | (1ULL << cfg->scl_gpio),
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&io_conf);

    //try toggling the sda
    for (int i = 0; i < 9; i++) {
        if (gpio_get_level(cfg->sda_gpio) == 1) break; 
        gpio_set_level(cfg->scl_gpio, 0);
        esp_rom_delay_us(5);
        gpio_set_level(cfg->scl_gpio, 1);
        esp_rom_delay_us(5);
    }
}