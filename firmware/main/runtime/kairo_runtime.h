#pragma once
#include <stddef.h>
#include "esp_err.h"
esp_err_t kairo_runtime_init(void);
esp_err_t kairo_runtime_run(const char *script,size_t length);
