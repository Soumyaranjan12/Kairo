#include "kairo_buttons.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

esp_err_t kairo_buttons_init(void) {
    const uint64_t other_buttons = (1ULL << 0) | (1ULL << 37) |
                                   (1ULL << 39) | (1ULL << 40);
    const gpio_config_t other_cfg = {
        .pin_bit_mask = other_buttons,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&other_cfg);
    if (err != ESP_OK) return err;

    /* GPIO3 is active-high. Match the vendor hardware test's pull-down so
       an idle/floating power key cannot trigger the 3-second shutdown path. */
    const gpio_config_t power_cfg = {
        .pin_bit_mask = 1ULL << 3,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    err = gpio_config(&power_cfg);
    if (err == ESP_OK) {
        ESP_LOGI("kairo_buttons", "GPIO3 power key configured active-high with pull-down");
    }
    return err;
}

void kairo_buttons_read(kairo_buttons_state_t *s) {
    if (!s) return;
    s->boot = gpio_get_level(0) == 0;
    s->power = gpio_get_level(3) == 1;
    s->volume_down = gpio_get_level(39) == 0;
    s->volume_up = gpio_get_level(40) == 0;
    s->charging = gpio_get_level(37) != 0;
}

void kairo_buttons_power_off(void) {
    ESP_LOGW("kairo_power", "Power-off requested; muting amplifier and blanking display");
    gpio_set_level(4, 0);
    gpio_set_level(13, 0);
    vTaskDelay(pdMS_TO_TICKS(150));
    /* GPIO2 is the board's power-off latch; it stays low during normal operation. */
    gpio_set_level(2, 1);
    for (;;) vTaskDelay(portMAX_DELAY);
}
