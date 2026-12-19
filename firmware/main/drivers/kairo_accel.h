#pragma once
#include <stdint.h>
#include "esp_err.h"
esp_err_t kairo_accel_init(void);
esp_err_t kairo_accel_read(int16_t *x,int16_t *y,int16_t *z);
