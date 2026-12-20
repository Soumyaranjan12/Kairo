#pragma once
#include "esp_err.h"
esp_err_t kairo_display_init(void);
esp_err_t kairo_display_attach_touch(void);
esp_err_t kairo_display_set_status(const char *status);
esp_err_t kairo_display_show_touch_target(int x,int y,int step);
esp_err_t kairo_display_clear_touch_target(void);

esp_err_t kairo_display_show_notification(const char *app,const char *title,const char *message);

esp_err_t kairo_display_next_watchface(int direction);
