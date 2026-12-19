#pragma once
#include <stdbool.h>
#include "esp_err.h"
typedef struct { bool boot; bool power; bool volume_down; bool volume_up; bool charging; } kairo_buttons_state_t;
esp_err_t kairo_buttons_init(void);
void kairo_buttons_read(kairo_buttons_state_t *state);

void kairo_buttons_power_off(void);
