#pragma once
#include <stdbool.h>
#include "esp_err.h"
esp_err_t kairo_touch_init(void);
bool kairo_touch_read(int *screen_x,int *screen_y);
esp_err_t kairo_touch_calibrate(void);
