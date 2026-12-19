#pragma once

#include "esp_err.h"

/**
 * Initialize safe board GPIO states and the shared I2C master bus.
 *
 * Safe defaults: power-off latch low, speaker amplifier disabled, and LCD
 * backlight disabled. The function probes the known v1.2 I2C peripherals and
 * logs what is present. It does not initialize display, touch, or audio chips.
 */
esp_err_t kairo_board_init(void);
