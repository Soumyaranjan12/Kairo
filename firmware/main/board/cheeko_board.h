#pragma once
#include "esp_err.h"
#include "driver/i2c_master.h"
esp_err_t kairo_board_init(void);
i2c_master_bus_handle_t kairo_board_i2c_bus(void);
