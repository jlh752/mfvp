#include "storage.h"
#include "esp_log.h"
#include "driver/spi_common.h"
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"
#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"

static const char *TAG = "storage";

static sdmmc_card_t *sdcard;

esp_err_t storage_init(storage_cfg_t* cfg)
{
    ESP_LOGI(TAG, "Mounting SD card");

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.flags = SDMMC_HOST_FLAG_1BIT;

    sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT();
    slot_config.width = 1;
    slot_config.cmd = cfg->cmd_gpio;
    slot_config.clk = cfg->clock_gpio;
    slot_config.d0  = cfg->d0_gpio;

    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 12,
        .allocation_unit_size = 16 * 1024
    };

    esp_err_t ret = esp_vfs_fat_sdmmc_mount(
        LVGL_FS_SD_MOUNT_POINT,
        &host,
        &slot_config,
        &mount_config,
        &sdcard
    );

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to mount SD card (%s)", esp_err_to_name(ret));
        return ESP_ERR_INVALID_RESPONSE;
    }

    ESP_LOGI(TAG, "SD card mounted");
    sdmmc_card_print_info(stdout, sdcard);
    
    return ESP_OK;
}

esp_err_t storage_spi_init(storage_spi_cfg_t* cfg)
{
    ESP_LOGI(TAG, "Mounting SD card (SPI mode)");

    esp_err_t ret;

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = cfg->host_id;
    host.max_freq_khz = 10000;

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.host_id = cfg->host_id;
    slot_config.gpio_cs = cfg->cs_gpio;
esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024
    };
ESP_LOGI(TAG, "Testing SPI MISO idle state: %d", gpio_get_level(GPIO_NUM_13));
    ret = esp_vfs_fat_sdspi_mount(
        LVGL_FS_SD_MOUNT_POINT,
        &host,
        &slot_config,
        &mount_config,
        &sdcard
    );

    if (ret != ESP_OK) {
        if (ret == ESP_FAIL) {
            ESP_LOGE(TAG, "Failed to mount filesystem. ");
        } else {
            ESP_LOGE(TAG, "Failed to initialize the card (%s). ", esp_err_to_name(ret));
        }
        return ret;
    }

    ESP_LOGI(TAG, "SD card mounted (SPI)");
    sdmmc_card_print_info(stdout, sdcard);

    return ESP_OK;
}