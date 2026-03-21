#include "drv2605.h"
#include "event_bus.h"
#include "esp_log.h"
#include "esp_err.h"
#include <string.h>

#define DRV2605_ADDR 0x5A
#define REG_STATUS 0x00
#define REG_MODE 0x01
#define REG_RTPIN 0x02
#define REG_LIBRARY 0x03
#define REG_WAVESEQ1 0x04
#define REG_GO  0x0C
#define REG_FEEDBACK 0x16
#define REG_CONTROL3 0x1A
#define DEFAULT_BRAKE 0x36

static const char *TAG = "DRV2605";
static drv2605_t dev;

const event_listener_t* haptic_listener_create();

static esp_err_t write_reg(uint8_t reg, uint8_t val) {
    uint8_t data[2] = {reg, val};
    return i2c_master_transmit(dev.i2c_dev, data, 2, -1);
}

esp_err_t drv2605_init(drv2605_config_t* cfg) {
    i2c_master_bus_handle_t bus_handle = NULL;

    if (cfg->scl_gpio != GPIO_NUM_NC && cfg->sda_gpio != GPIO_NUM_NC) {
        i2c_master_bus_config_t bus_cfg = {
            .i2c_port = cfg->i2c_port,
            .sda_io_num = cfg->sda_gpio,
            .scl_io_num = cfg->scl_gpio,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .flags.enable_internal_pullup = true
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus_handle));
    } else {
        i2c_master_get_bus_handle(cfg->i2c_port, &bus_handle);
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = DRV2605_ADDR,
        .scl_speed_hz = 100000,
        .scl_wait_us = 200000,
    };

    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_cfg, &dev.i2c_dev));

    write_reg(REG_MODE, 0x00); 
    
    uint8_t fb_val = (cfg->motor_type == DRV2605_MOTOR_LRA) ? 0x80 : 0x00;
    write_reg(REG_FEEDBACK, fb_val | DEFAULT_BRAKE);
    write_reg(REG_LIBRARY, 3);

    event_bus_register(haptic_listener_create());
    
    return ESP_OK;
}

static void on_event(void *ctx, const event_t *event){
    ESP_LOGI(TAG, "%d", event->type);
    switch (event->type) {
        case EVENT_TYPE_HAPTIC:
        write_reg(REG_WAVESEQ1, event->data.haptic.effect1);
        write_reg(REG_WAVESEQ1+1, event->data.haptic.effect2);
        write_reg(REG_WAVESEQ1+2, event->data.haptic.effect3);
        write_reg(REG_WAVESEQ1+3, event->data.haptic.effect4);
        write_reg(REG_WAVESEQ1+4, event->data.haptic.effect5);
        write_reg(REG_WAVESEQ1+5, event->data.haptic.effect6);
        write_reg(REG_WAVESEQ1+6, event->data.haptic.effect7);
        write_reg(REG_WAVESEQ1+7, event->data.haptic.effect8);
        write_reg(REG_GO, 0x01);
            break;
        default:
            break;
    }
}

const event_listener_t* haptic_listener_create(){
    ESP_LOGI(TAG, "haptic_listener_create");
    static event_listener_t listener;
    listener.on_event = on_event;
    listener.filter.events = EVENT_MASK(EVENT_TYPE_HAPTIC);
    listener.filter.states = 0;
    listener.ctx = &listener;
    return &listener;
}