#include "driver/i2c_master.h"
#include "driver/gpio.h"

#define HAPTIC_EFFECT_COUNT 123

typedef enum {
    DRV2605_MOTOR_ERM = 0,
    DRV2605_MOTOR_LRA = 1
} drv2605_motor_type_t;

typedef struct {
    i2c_master_dev_handle_t i2c_dev;
    uint8_t sequence[8];
    uint8_t seq_index;
} drv2605_t;

typedef struct {
    gpio_num_t sda_gpio;
    gpio_num_t scl_gpio;
    i2c_port_t i2c_port;
    drv2605_motor_type_t motor_type;
} drv2605_config_t;

esp_err_t drv2605_init(drv2605_config_t* cfg);
void drv2605_add_waveform(uint8_t effect_id);
esp_err_t drv2605_go();