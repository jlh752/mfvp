#include "nfc.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <string.h>

#include "pn532_driver_i2c.h"
#include "pn532.h"

#include "event_bus.h"

#define MAX_PAYLOAD 256
#define NDEF_HEADER_PAGES 4
#define NDEF_BUFFER_SIZE 16
#define NDEF_PAGE_SIZE 4
#define NDEF_EOF 0xFE

#define NFC_FOUND_DEBOUNCE_MS 300
#define NFC_REMOVED_DEBOUNCE_MS 300
#define NFC_READ_DEBOUNCE_MS 500

static const char *TAG = "nfc";

static pn532_io_t pn532_io;

static bool tag_present = false;
static bool tag_read = false;

static int64_t last_detected_ms = 0;
static int64_t last_lost_ms = 0;
static int64_t last_read_ms = 0;

static bool found_posted = false;
static bool removed_posted = true;

static bool parse_ndef_text(const uint8_t *data, size_t len, char *out, size_t out_len);
static void nfc_task(void *arg);

esp_err_t nfc_init(const nfc_config_t *cfg)
{
    ESP_LOGI(TAG, "Initializing PN532 (I2C)");

    if(cfg->rst_gpio != GPIO_NUM_NC){
        gpio_reset_pin(cfg->rst_gpio);
        gpio_set_direction(cfg->rst_gpio, GPIO_MODE_OUTPUT);

        gpio_set_level(cfg->rst_gpio, 0);
        vTaskDelay(pdMS_TO_TICKS(50));
        gpio_set_level(cfg->rst_gpio, 1);
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    esp_err_t err = pn532_new_driver_i2c(
        cfg->sda_gpio,
        cfg->scl_gpio,
        cfg->rst_gpio,
        cfg->irq_gpio,
        cfg->i2c_port,
        &pn532_io);

    if(err != ESP_OK){
        ESP_LOGE(TAG, "PN532 driver init failed");
        return err;
    }

    do {
        err = pn532_init(&pn532_io);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "PN532 init failed, retrying...");
            pn532_release(&pn532_io);
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    } while (err != ESP_OK);

    xTaskCreatePinnedToCore(
        nfc_task,
        "nfc_task",
        4096,
        NULL,
        5,
        NULL,
        1);

    return ESP_OK;
}


//parse ndef file format to return text content
static bool parse_ndef_text(const uint8_t *data, size_t len, char *out, size_t out_len)
{
    for (size_t i = 0; i + 5 < len; i++) {
        if (data[i] == 0x03) { 
            uint8_t payload_len = data[i + 4];
            if (data[i + 5] != 'T') return false;

            uint8_t status = data[i + 6];
            uint8_t lang_len = status & 0x3F;

            const uint8_t *text = &data[i + 7 + lang_len];
            size_t text_len = payload_len - 1 - lang_len;

            if (text_len >= out_len)
                text_len = out_len - 1;

            memcpy(out, text, text_len);
            out[text_len] = '\0';
            return true;
        }
    }
    return false;
}

static void nfc_task(void *arg)
{
    while (1) {
        uint32_t now_ms = pdTICKS_TO_MS(xTaskGetTickCount());
        uint8_t uid[7];
        uint8_t uid_len;

        bool detected =
            (pn532_read_passive_target_id(
                &pn532_io,
                PN532_BRTY_ISO14443A_106KBPS,
                uid,
                &uid_len,
                100) == ESP_OK);

        if (detected) {
            last_detected_ms = now_ms;
            removed_posted = false;

            if (!found_posted &&
                (now_ms - last_lost_ms) >= NFC_FOUND_DEBOUNCE_MS) {

                tag_present = true;
                tag_read = false;
                found_posted = true;

                event_t e = {.type = EVENT_TYPE_NFC_FOUND};
                event_bus_post(&e);
            }
        } else {
            last_lost_ms = now_ms;
            found_posted = false;

            if (!removed_posted &&
                (now_ms - last_detected_ms) >= NFC_REMOVED_DEBOUNCE_MS) {

                tag_present = false;
                tag_read = false;
                removed_posted = true;

                event_t e = {.type = EVENT_TYPE_NFC_REMOVED};
                event_bus_post(&e);
            }
        }

        if (detected && tag_present && !tag_read &&
            (now_ms - last_read_ms) >= NFC_READ_DEBOUNCE_MS) {
            NTAG2XX_MODEL model;
            if (ntag2xx_get_model(&pn532_io, &model) != ESP_OK){
                goto delay;
            }

            int page_max = (model == NTAG2XX_NTAG213) ? 45 :
                (model == NTAG2XX_NTAG215) ? 135 :
                (model == NTAG2XX_NTAG216) ? 231 : 0;

            if (!page_max){
                goto delay;
            }

            uint8_t ndef[MAX_PAYLOAD];
            size_t len = 0;
            bool done = false;
            for (int page = NDEF_HEADER_PAGES; page < page_max && !done; page += NDEF_PAGE_SIZE) {
                uint8_t buf[NDEF_BUFFER_SIZE];
                if (ntag2xx_read_page(&pn532_io, page, buf, NDEF_BUFFER_SIZE) != ESP_OK){
                    break;
                }

                for (int i = 0; i < NDEF_BUFFER_SIZE; i++) {
                    if (len >= sizeof(ndef)) {
                        done = true;
                        break;
                    }

                    ndef[len++] = buf[i];

                    if (buf[i] == NDEF_EOF) {
                        done = true;
                        break;
                    }
                }
            }

            event_t evt = {.type = EVENT_TYPE_NFC_READ};
            if (parse_ndef_text(ndef, len, evt.data.nfc.text, sizeof(evt.data.nfc.text))) {
                event_bus_post(&evt);
                last_read_ms = now_ms;
                tag_read = true;
            }
        }

    delay:
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}