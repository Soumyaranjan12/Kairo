#include <inttypes.h>

#include "esp_chip_info.h"
#include "cheeko_board.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_idf_version.h"

#define KAIRO_FIRMWARE_NAME "Kairo"
#define KAIRO_FIRMWARE_VERSION "0.1.0-dev"
#define KAIRO_BOARD_NAME "Cheeko Gotchi"
#define KAIRO_BOARD_REVISION "v1.2"

static const char *TAG = "kairo";

void app_main(void)
{
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "%s firmware %s", KAIRO_FIRMWARE_NAME, KAIRO_FIRMWARE_VERSION);
    ESP_LOGI(TAG, "Target board: %s %s", KAIRO_BOARD_NAME, KAIRO_BOARD_REVISION);
    ESP_LOGI(TAG, "ESP-IDF: %s", esp_get_idf_version());
    ESP_LOGI(TAG, "Chip: ESP32-S3, %d core(s), revision %d",
             chip_info.cores, chip_info.revision);
    ESP_LOGI(TAG, "Free heap: %" PRIu32 " bytes", esp_get_free_heap_size());
    const esp_err_t board_err = kairo_board_init();
    if (board_err == ESP_OK) {
        ESP_LOGI(TAG, "Board safe-state and I2C discovery completed.");
    } else {
        ESP_LOGE(TAG, "Board initialization failed: %s", esp_err_to_name(board_err));
    }
    ESP_LOGI(TAG, "========================================");
}
