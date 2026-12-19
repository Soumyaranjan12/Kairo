#pragma once
#include <stddef.h>
#include "esp_err.h"
esp_err_t kairo_network_init(void);
esp_err_t kairo_network_set_credentials(const char *ssid,const char *password);
esp_err_t kairo_network_status_json(char *out,size_t capacity);
