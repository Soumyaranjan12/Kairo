#include "cheeko_board.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"

static const char *TAG = "kairo_board";

enum {
    PIN_POWER_OFF = 2,
    PIN_SPEAKER_AMP_ENABLE = 4,
    PIN_LCD_BACKLIGHT = 13,

    PIN_I2C_SCL = 11,
    PIN_I2C_SDA = 12,

    I2C_ADDR_CST810 = 0x15,
    I2C_ADDR_ES8311 = 0x18,
    I2C_ADDR_LIS2DH12 = 0x19,
    I2C_ADDR_ES7210 = 0x40,
};

static i2c_master_bus_handle_t s_i2c_bus;

typedef struct {
    uint8_t address;
    const char *name;
} board_i2c_device_t;

static const board_i2c_device_t s_known_devices[] = {
    { I2C_ADDR_CST810, "CST810 touch controller" },
    { I2C_ADDR_ES8311, "ES8311 speaker codec" },
    { I2C_ADDR_LIS2DH12, "LIS2DH12 accelerometer" },
    { I2C_ADDR_ES7210, "ES7210 microphone ADC" },
};

static esp_err_t board_safe_gpio_init(void)
{
    const uint64_t output_mask =
        (1ULL << PIN_POWER_OFF) |
        (1ULL << PIN_SPEAKER_AMP_ENABLE) |
        (1ULL << PIN_LCD_BACKLIGHT);

    const gpio_config_t outputs = {
        .pin_bit_mask = output_mask,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    esp_err_t err = gpio_config(&outputs);
    if (err != ESP_OK) {
        return err;
    }

    // GPIO2 high can cut battery power. Keep all switched outputs inactive.
    if ((err = gpio_set_level(PIN_POWER_OFF, 0)) != ESP_OK) return err;
    if ((err = gpio_set_level(PIN_SPEAKER_AMP_ENABLE, 0)) != ESP_OK) return err;
    if ((err = gpio_set_level(PIN_LCD_BACKLIGHT, 0)) != ESP_OK) return err;

    ESP_LOGI(TAG, "Safe GPIO state applied (power latch low, amp/backlight off)");
    return ESP_OK;
}

static esp_err_t board_i2c_init(void)
{
    const i2c_master_bus_config_t config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_NUM_0,
        .scl_io_num = PIN_I2C_SCL,
        .sda_io_num = PIN_I2C_SDA,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    return i2c_new_master_bus(&config, &s_i2c_bus);
}

static void board_i2c_probe_known_devices(void)
{
    for (size_t i = 0; i < sizeof(s_known_devices) / sizeof(s_known_devices[0]); ++i) {
        const board_i2c_device_t *device = &s_known_devices[i];
        const esp_err_t err = i2c_master_probe(s_i2c_bus, device->address, 50);

        if (err == ESP_OK) {
            ESP_LOGI(TAG, "I2C 0x%02X: found %s", device->address, device->name);
        } else {
            ESP_LOGW(TAG, "I2C 0x%02X: %s not detected (%s)",
                     device->address, device->name, esp_err_to_name(err));
        }
    }
}

esp_err_t kairo_board_init(void)
{
    if (s_i2c_bus != NULL) {
        return ESP_OK;
    }

    esp_err_t err = board_safe_gpio_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Safe GPIO initialization failed: %s", esp_err_to_name(err));
        return err;
    }

    err = board_i2c_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C master initialization failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "I2C master ready on SDA=%d SCL=%d at 400 kHz", PIN_I2C_SDA, PIN_I2C_SCL);
    board_i2c_probe_known_devices();
    return ESP_OK;
}

i2c_master_bus_handle_t kairo_board_i2c_bus(void) { return s_i2c_bus; }
