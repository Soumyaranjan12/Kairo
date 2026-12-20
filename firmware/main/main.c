#include <inttypes.h>
#include <stdlib.h>
#include <time.h>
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
#include "drivers/kairo_ble.h"
#include "runtime/kairo_runtime.h"
#include "network/kairo_network.h"

#define KAIRO_VERSION "0.5.0-wasm"

static const char *TAG = "kairo";

void app_main(void)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    setenv("TZ", "IST-5:30", 1);
    tzset();
    ESP_LOGI(TAG, "Kairo %s | Cheeko Gotchi v1.2 | ESP-IDF %s",
             KAIRO_VERSION, esp_get_idf_version());
    ESP_LOGI(TAG, "Reset reason=%d", (int)esp_reset_reason());
    ESP_LOGI(TAG, "ESP32-S3 cores=%d rev=%d free_heap=%" PRIu32,
             chip.cores, chip.revision, esp_get_free_heap_size());

    // Preserve provisioned credentials and device state. Never auto-erase NVS.
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS init failed (%s); refusing automatic erase",
                 esp_err_to_name(err));
        return;
    }

    err = kairo_board_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Board safety/I2C init failed: %s", esp_err_to_name(err));
        return;
    }

    err = kairo_display_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Display init failed: %s", esp_err_to_name(err));
    } else {
        (void)kairo_display_set_status("KAIRO STARTING");
    }

    err = kairo_buttons_init();
    if (err != ESP_OK) ESP_LOGW(TAG, "Buttons init: %s", esp_err_to_name(err));

    err = kairo_touch_init();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Touch init: %s", esp_err_to_name(err));
    } else if (kairo_display_attach_touch() != ESP_OK) {
        ESP_LOGW(TAG, "Touch UI attachment failed");
    }

    // BOOT is a calibration/service input only; GPIO3 remains the power key.
    kairo_buttons_state_t initial = {0};
    kairo_buttons_read(&initial);
    if (initial.boot || (initial.volume_up && initial.volume_down)) {
        ESP_LOGW(TAG, "Touch calibration requested (BOOT or both volume keys)");
        err = kairo_touch_calibrate();
        if (err != ESP_OK) ESP_LOGW(TAG, "Touch calibration: %s", esp_err_to_name(err));
    }

    err = kairo_accel_init();
    if (err != ESP_OK) ESP_LOGW(TAG, "Accelerometer init: %s", esp_err_to_name(err));

    // The app runtime and app volume are optional: neither may prevent the OS booting.
    err = kairo_runtime_init();
    if (err != ESP_OK) ESP_LOGW(TAG, "WASM runtime unavailable: %s", esp_err_to_name(err));

    (void)kairo_display_set_status("KAIRO READY");
    ESP_LOGI(TAG, "Core system ready; GPIO3 long-press shuts down; GPIO2 latch held low");

    // Radios are brought up after the local UI is ready. Their failures are non-fatal.
    err = kairo_network_init();
    if (err != ESP_OK) ESP_LOGW(TAG, "Wi-Fi service: %s", esp_err_to_name(err));
    err = kairo_ble_init();
    if (err != ESP_OK) ESP_LOGW(TAG, "BLE service: %s", esp_err_to_name(err));

    TickType_t last = xTaskGetTickCount();
    unsigned power_hold_ticks = 0;
    unsigned log_divider = 0;
    bool previous_volume_up = false;
    bool previous_volume_down = false;
    for (;;) {
        kairo_buttons_state_t buttons = {0};
        kairo_buttons_read(&buttons);

        // Volume keys browse the ten built-in animated watch faces.
        if (buttons.volume_up && !previous_volume_up) (void)kairo_display_next_watchface(1);
        if (buttons.volume_down && !previous_volume_down) (void)kairo_display_next_watchface(-1);
        previous_volume_up = buttons.volume_up;
        previous_volume_down = buttons.volume_down;

        // 60 x 50 ms = 3 seconds. Keep the vendor power-key semantics.
        if (buttons.power) {
            if (power_hold_ticks < 60) power_hold_ticks++;
        } else {
            power_hold_ticks = 0;
        }
        if (power_hold_ticks == 60) kairo_buttons_power_off();

        if ((buttons.boot || buttons.volume_down || buttons.volume_up) &&
            (log_divider % 4U == 0U)) {
            ESP_LOGI(TAG, "Buttons BOOT=%d VOL-=%d VOL+=%d CHG=%d",
                     buttons.boot, buttons.volume_down, buttons.volume_up,
                     buttons.charging);
        }

        if ((log_divider++ % 20U) == 0U) {
            int16_t ax = 0, ay = 0, az = 0;
            if (kairo_accel_read(&ax, &ay, &az) == ESP_OK) {
                ESP_LOGD(TAG, "Accel=%d,%d,%d", ax, ay, az);
            }
        }
        vTaskDelayUntil(&last, pdMS_TO_TICKS(50));
    }
}
