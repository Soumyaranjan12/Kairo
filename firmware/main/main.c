#include <inttypes.h>
#include "esp_chip_info.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_idf_version.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cheeko_board.h"
#include "drivers/kairo_display.h"
#include "drivers/kairo_touch.h"
#include "drivers/kairo_accel.h"
#include "drivers/kairo_buttons.h"
#include "drivers/kairo_audio.h"
#include "drivers/kairo_ble.h"
#include "runtime/kairo_runtime.h"
#include "network/kairo_network.h"

#define KAIRO_VERSION "0.4.1-dev"

static const char *TAG = "kairo";

void app_main(void)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);

    ESP_LOGI(TAG, "Kairo %s | Cheeko Gotchi v1.2 | ESP-IDF %s",
             KAIRO_VERSION, esp_get_idf_version());
    ESP_LOGI(TAG, "ESP32-S3 cores=%d rev=%d free_heap=%" PRIu32,
             chip.cores, chip.revision, esp_get_free_heap_size());

    // Never erase NVS automatically: it may contain provisioned Wi-Fi credentials
    // or device state. Recovery must be an explicit, documented service operation.
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS initialization failed (%s); refusing automatic erase",
                 esp_err_to_name(err));
        return;
    }

    ESP_ERROR_CHECK(kairo_board_init());

    err = kairo_display_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Display initialization failed: %s", esp_err_to_name(err));
    } else {
        (void)kairo_display_set_status("INITIALIZING");
    }

    err = kairo_buttons_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Buttons: %s", esp_err_to_name(err));
    }

    err = kairo_touch_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Touch: %s", esp_err_to_name(err));
    } else {
        err = kairo_display_attach_touch();
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Touch UI: %s", esp_err_to_name(err));
        }
    }

    kairo_buttons_state_t initial = {0};
    kairo_buttons_read(&initial);
    if (initial.boot) {
        err = kairo_touch_calibrate();
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Touch calibration: %s", esp_err_to_name(err));
        }
    }

    err = kairo_accel_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Accelerometer: %s", esp_err_to_name(err));
    }

    err = kairo_audio_init();
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Audio codecs and I2S initialized");
        err = kairo_audio_play_tone(880, 70);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Startup tone: %s", esp_err_to_name(err));
        }
    } else {
        ESP_LOGW(TAG, "Audio: %s", esp_err_to_name(err));
    }

    // Mount the app volume and execute the bundled hello app (or a safe
    // embedded smoke test when the app partition has not been provisioned).
    err = kairo_runtime_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Application runtime: %s", esp_err_to_name(err));
    }

    err = kairo_network_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Network: %s", esp_err_to_name(err));
    }

    err = kairo_ble_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "BLE: %s", esp_err_to_name(err));
    }

    (void)kairo_display_set_status("KAIRO READY");

    TickType_t last = xTaskGetTickCount();
    unsigned power_hold_ticks = 0;

    for (;;) {
        int x = 0, y = 0;
        if (kairo_touch_read(&x, &y)) {
            ESP_LOGD(TAG, "Touch screen=%d,%d", x, y);
        }

        int16_t ax = 0, ay = 0, az = 0;
        if (kairo_accel_read(&ax, &ay, &az) == ESP_OK) {
            ESP_LOGD(TAG, "Accel=%d,%d,%d", ax, ay, az);
        }

        kairo_buttons_state_t buttons = {0};
        kairo_buttons_read(&buttons);

        if (buttons.power) {
            if (power_hold_ticks < 60) {
                power_hold_ticks++;
            }
        } else {
            power_hold_ticks = 0;
        }

        if (power_hold_ticks >= 60) {
            kairo_buttons_power_off();
        }

        if (buttons.boot || buttons.power || buttons.volume_down || buttons.volume_up) {
            ESP_LOGI(TAG, "Buttons boot=%d power=%d vol-=%d vol+=%d charging=%d",
                     buttons.boot, buttons.power, buttons.volume_down,
                     buttons.volume_up, buttons.charging);
        }

        int mic_peak = 0;
        if (kairo_audio_read_mic_peak(&mic_peak) == ESP_OK) {
            ESP_LOGD(TAG, "Microphone peak=%d", mic_peak);
        }

        vTaskDelayUntil(&last, pdMS_TO_TICKS(50));
    }
}
