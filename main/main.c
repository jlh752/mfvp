
#include "sdkconfig.h"
#include "esp_log.h"

#include "nfc.h"
#include "event_bus.h"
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
#include "encoder_input.h"
#include "pot_input.h"
#include "drv2605.h"
#include "sound.h"

static const char *TAG = "main";

//35,36,37 = psram
//dont use 0



static const gpio_num_t SPI2_MISO = GPIO_NUM_4;
static const gpio_num_t SPI2_CLOCK = GPIO_NUM_5;
static const gpio_num_t SPI2_MOSI = GPIO_NUM_6;
static const gpio_num_t SD_CS = GPIO_NUM_7;
static const gpio_num_t SND_LRC = GPIO_NUM_15;
static const gpio_num_t SND_CLRK = GPIO_NUM_16;
static const gpio_num_t SND_DIN = GPIO_NUM_17;
static const gpio_num_t LED_DATA = GPIO_NUM_18;
static const gpio_num_t LED_ACTIVATOR = GPIO_NUM_8;
//3 pot
static const gpio_num_t BTN_A = GPIO_NUM_46;
static const gpio_num_t BTN_B = GPIO_NUM_9;
static const gpio_num_t I2C_SCL = GPIO_NUM_10;
static const gpio_num_t NFC_IRQ = GPIO_NUM_11;
static const gpio_num_t NFC_RST = GPIO_NUM_12;
static const gpio_num_t I2C_SDA = GPIO_NUM_13;
//14 dead (leaking) :(
static const gpio_num_t SWITCH_A = GPIO_NUM_14;

static const gpio_num_t TOUCH_IRQ = GPIO_NUM_1;
static const gpio_num_t SPI_MISO = GPIO_NUM_2;
static const gpio_num_t SPI_MOSI = GPIO_NUM_42;
static const gpio_num_t TOUCH_CS = GPIO_NUM_41;
static const gpio_num_t SPI_CLOCK = GPIO_NUM_40;
static const gpio_num_t TFT_DC = GPIO_NUM_39;
static const gpio_num_t TFT_RESET = GPIO_NUM_38;
//37 system :(
//36 system :(
//35 system :(
//0 system? :(
static const gpio_num_t TFT_CS = GPIO_NUM_45;
//48 system led :(
static const gpio_num_t LCD_ACTIVATOR = GPIO_NUM_47;
//21
//20
//19

static const gpio_num_t SD_MMC_CMD = GPIO_NUM_NC;
static const gpio_num_t SD_MMC_CLK = GPIO_NUM_NC;
static const gpio_num_t SD_MMC_D0 = GPIO_NUM_NC;

#define LED_COUNT 12

static const adc_channel_t POT_A = ADC_CHANNEL_2;
#define POT_ADC_NUM ADC_UNIT_1

#define I2C_PORT I2C_NUM_0

#define SPI_HOST SPI2_HOST
#define SPI_SD_HOST SPI3_HOST

#define STORAGE_MODE_SPI 1

static void cfg_pins();
static const event_listener_t *main_events_create_listener();
static void on_event(void *ctx, const event_t *event);

void app_main()
{
    cfg_pins();

    vTaskDelay(pdMS_TO_TICKS(50));

    spi_cfg_t spi_cfg = {
        .mosi_gpio = SPI_MOSI,
        .miso_gpio = SPI_MISO,
        .clock_gpio = SPI_CLOCK,
        .host_id = SPI_HOST
    };
    hw_spi_init(&spi_cfg);

    i2c_cfg_t i2c_cfg = {
        .scl_gpio = I2C_SCL,
        .sda_gpio = I2C_SDA,
        .port = I2C_PORT
    };
    hw_i2c_init(&i2c_cfg);
    
    vTaskDelay(pdMS_TO_TICKS(50));
    if(STORAGE_MODE_SPI){
        spi_cfg_t spi2_cfg = {
            .mosi_gpio = SPI2_MOSI,
            .miso_gpio = SPI2_MISO,
            .clock_gpio = SPI2_CLOCK,
            .host_id = SPI_SD_HOST
        };
        hw_spi_init(&spi2_cfg);

        storage_spi_cfg_t storage_cfg = {
            .cs_gpio = SD_CS,
            .host_id = SPI_SD_HOST
        };
        storage_spi_init(&storage_cfg);
    }else{
        storage_cfg_t storage_cfg = {
            .cmd_gpio = SD_MMC_CMD,
            .clock_gpio = SD_MMC_CLK,
            .d0_gpio = SD_MMC_D0
        };
        storage_init(&storage_cfg);
    }
    
    event_bus_init();
    event_bus_register(main_events_create_listener());

    display_cfg_t display_cfg = {
        .cs_gpio = TFT_CS,
        .dc_gpio = TFT_DC,
        .reset_gpio = TFT_RESET,
        .host_id = SPI_HOST
    };
    display_init(&display_cfg);

    vTaskDelay(pdMS_TO_TICKS(50));

    touch_cfg_t touch_cfg = {
        .cs_gpio = TOUCH_CS,
        .irq_gpio = TOUCH_IRQ,
        .host_id = SPI_HOST
    };
    touch_init(&touch_cfg);

    ESP_ERROR_CHECK(lvgl_port_init());

    button_input_init();
    button_input_add(BTN_A, BUTTON_TYPE_A);
    button_input_add(BTN_B, BUTTON_TYPE_B);
    button_input_add(SWITCH_A, BUTTON_TYPE_C);

    pot_input_init(POT_ADC_NUM);
    pot_input_add(POT_A, POT_TYPE_A, 0, MAX_VOLUME, false);
    vTaskDelay(pdMS_TO_TICKS(50));

    sound_config_t sound_cfg = {
        .i2s_port = I2S_NUM_1,
        .bclk = SND_CLRK,
        .lrc = SND_LRC,
        .din = SND_DIN
    };
    audio_init(&sound_cfg);

    scene_params_t scene_cfg = {
        .allow_cravings = button_is_down(SWITCH_A)
    };
    
    ledstrip_init(LED_DATA, LED_COUNT, 64);

    init_scene_manager(&scene_cfg);

    game_state_set(GAME_STATE_RUNNING);

    nfc_config_t nfc_cfg = {
        .i2c_port = I2C_PORT,
        .scl_gpio = GPIO_NUM_NC,
        .sda_gpio = GPIO_NUM_NC,
        .irq_gpio = NFC_IRQ,
        .rst_gpio = NFC_RST
    };
    nfc_init(&nfc_cfg);
    
    drv2605_config_t haptic_cfg = {
        .i2c_port = I2C_PORT,
        .scl_gpio = GPIO_NUM_NC,//purposely not feeding these in so it uses existing i2c bus handle
        .sda_gpio = GPIO_NUM_NC,
        .motor_type = DRV2605_MOTOR_ERM
    };
    drv2605_init(&haptic_cfg);

    while (1) {
        lvgl_port_task();
    }
}

static void cfg_pins()
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << TFT_CS) | (1ULL << TOUCH_CS) | (1ULL << SD_CS),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE
    };
    gpio_config(&io_conf);

    gpio_config_t led_conf = {
        .pin_bit_mask = (1ULL << LED_ACTIVATOR),
        .mode = GPIO_MODE_OUTPUT_OD,
        .pull_up_en = GPIO_PULLDOWN_DISABLE,
    };
    gpio_config(&led_conf);

    gpio_config_t push_pull_conf = {
        .pin_bit_mask = (1ULL << LED_DATA) | (1ULL << LCD_ACTIVATOR),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE
    };
    gpio_config(&push_pull_conf);
    
    gpio_set_level(SD_CS, 1);
    gpio_set_level(TFT_CS, 1);
    gpio_set_level(TOUCH_CS, 1);
    
    gpio_set_level(LED_DATA, 0);
    gpio_set_level(LED_ACTIVATOR, 1);
    gpio_set_level(LCD_ACTIVATOR, 0);
}

static const event_listener_t *main_events_create_listener()
{
    static event_listener_t listener;
    listener.on_event = on_event;
    listener.filter.events = EVENT_MASK(EVENT_TYPE_SCENE_BOOTED);
    listener.filter.states = 0;
    listener.ctx = &listener;
    return &listener;
}

static void on_event(void *ctx, const event_t *event)
{
    switch (event->type) {
        case EVENT_TYPE_SCENE_BOOTED:
            gpio_set_level(LED_ACTIVATOR, 0);
            gpio_set_level(LCD_ACTIVATOR, 1);
            break;
        default:
            break;
    }
}