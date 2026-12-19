#pragma once
#include "esp_err.h"
esp_err_t kairo_display_init(void);

esp_err_t kairo_display_show_touch_target(int x,int y,int step);
