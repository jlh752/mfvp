
#include "sdkconfig.h"
#include "esp_log.h"

#include "nfc.h"
#include "event_bus.h"
#include "test_event_consumer.h"
#include "hw_spi.h"
#include "hw_i2c.h"
#include "display.h"
#include "lvgl_port.h"
#include "game_state.h"
#include "touch.h"
#include "storage.h"
#include "ledstrip.h"
#include "scene.h"
#include "button_input.h"
#include "drv2605.h"

static const char *TAG = "main";

static const gpio_num_t SD_MMC_CMD = GPIO_NUM_38;
static const gpio_num_t SD_MMC_CLK = GPIO_NUM_39;
static const gpio_num_t SD_MMC_D0 = GPIO_NUM_40;

static const gpio_num_t SPI_MOSI = GPIO_NUM_10;
static const gpio_num_t SPI_CLOCK = GPIO_NUM_11;
static const gpio_num_t SPI_MISO = GPIO_NUM_13;
static const gpio_num_t TFT_CS = GPIO_NUM_3;
static const gpio_num_t TFT_RESET = GPIO_NUM_46;
static const gpio_num_t TFT_DC = GPIO_NUM_9;

static const gpio_num_t TOUCH_CS = GPIO_NUM_12;
static const gpio_num_t TOUCH_IRQ = GPIO_NUM_14;

static const gpio_num_t I2C_SDA = GPIO_NUM_5;
static const gpio_num_t I2C_SCL = GPIO_NUM_6;
static const gpio_num_t NFC_RST = GPIO_NUM_47;
static const gpio_num_t NFC_IRQ = GPIO_NUM_21;

static const gpio_num_t LED_DATA = GPIO_NUM_18;

static const gpio_num_t BTN_A = GPIO_NUM_20;
static const gpio_num_t BTN_B = GPIO_NUM_19;
static const gpio_num_t SWITCH_A = GPIO_NUM_45;

#define NFC_I2C_PORT I2C_NUM_0

static void reset_spi_pins();
static void reset_i2c_bus();

void app_main()
{
    reset_spi_pins();
    reset_i2c_bus();
    vTaskDelay(pdMS_TO_TICKS(100));

    spi_cfg_t spi_cfg = {
        .mosi_gpio = SPI_MOSI,
        .miso_gpio = SPI_MISO,
        .clock_gpio = SPI_CLOCK
    };
    hw_spi_init(spi_cfg);

    i2c_cfg_t i2c_cfg = {
        .scl_gpio = I2C_SCL,
        .sda_gpio = I2C_SDA,
        .port = NFC_I2C_PORT
    };
    hw_i2c_init(i2c_cfg);
    
    vTaskDelay(pdMS_TO_TICKS(50));
    event_bus_init();

    display_cfg_t display_cfg = {
        .cs_gpio = TFT_CS,
        .dc_gpio = TFT_DC,
        .reset_gpio = TFT_RESET
    };
    display_init(display_cfg);

    vTaskDelay(pdMS_TO_TICKS(50));

    touch_cfg_t touch_cfg = {
        .cs_gpio = TOUCH_CS,
        .irq_gpio = TOUCH_IRQ
    };
    touch_init(touch_cfg);

    storage_cfg_t storage_cfg = {
        .cmd_gpio = SD_MMC_CMD,
        .clock_gpio = SD_MMC_CLK,
        .d0_gpio = SD_MMC_D0
    };
    storage_init(storage_cfg);

    ESP_ERROR_CHECK(lvgl_port_init());

    nfc_config_t nfc_cfg = {
        .i2c_port = NFC_I2C_PORT,
        .scl_gpio = GPIO_NUM_NC,
        .sda_gpio = GPIO_NUM_NC,
        .irq_gpio = NFC_IRQ,
        .rst_gpio = NFC_RST
    };
    ESP_ERROR_CHECK(nfc_init(&nfc_cfg));

    button_input_init();
    button_input_add(BTN_A, BUTTON_TYPE_A);
    button_input_add(BTN_B, BUTTON_TYPE_B);
    button_input_add(SWITCH_A, BUTTON_TYPE_C);

    ledstrip_init(LED_DATA);

    drv2605_config_t haptic_cfg = {
        .i2c_port = NFC_I2C_PORT,
        .scl_gpio = GPIO_NUM_NC,//purposely not feeding these in so it uses existing i2c bus handle
        .sda_gpio = GPIO_NUM_NC,
        .motor_type = DRV2605_MOTOR_ERM
    };
    drv2605_init(haptic_cfg);

    ui_listener_ctx_t ui_ctx;
    event_bus_register(ui_listener_create(&ui_ctx));

    init_scene_manager((scene_params_t){
        .allow_cravings = button_is_down(SWITCH_A)
    });

    game_state_set(GAME_STATE_RUNNING);

    ESP_LOGI(TAG, "spinning up main task...");

    while (1) {
        lvgl_port_task();
    }
}

static void reset_spi_pins()
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << TFT_CS) | (1ULL << TOUCH_CS) | (1ULL << SD_MMC_CMD),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(TFT_CS, 1);
    gpio_set_level(TOUCH_CS, 1);
}

static void reset_i2c_bus() {
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << I2C_SDA) | (1ULL << I2C_SCL),
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&io_conf);

    //try toggling the sda
    for (int i = 0; i < 9; i++) {
        if (gpio_get_level(I2C_SDA) == 1) break; 
        gpio_set_level(I2C_SCL, 0);
        esp_rom_delay_us(5);
        gpio_set_level(I2C_SCL, 1);
        esp_rom_delay_us(5);
    }
}