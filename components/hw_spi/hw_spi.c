#include "hw_spi.h"
#include "driver/spi_master.h"
#include "esp_log.h"

static const char *TAG = "hw_spi";

static const int SPI_MAX_TRANSFER_SIZE = 32768;

void hw_spi_init(spi_cfg_t* cfg)
{
    ESP_LOGI(TAG, "Initializing SPI bus (MOSI:%d, MISO:%d, CLK:%d)",
             cfg->mosi_gpio, cfg->miso_gpio, cfg->clock_gpio);
    spi_bus_config_t buscfg = {
        .mosi_io_num = cfg->mosi_gpio,
        .miso_io_num = cfg->miso_gpio,
        .sclk_io_num = cfg->clock_gpio,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = SPI_MAX_TRANSFER_SIZE,.flags = SPICOMMON_BUSFLAG_MASTER,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(cfg->host_id, &buscfg, SPI_DMA_CH_AUTO));
    ESP_LOGI(TAG, "SPI initialized");
}