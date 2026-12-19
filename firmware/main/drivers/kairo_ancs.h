#pragma once
#include <stdint.h>
#include "host/ble_gap.h"
void kairo_ancs_start(uint16_t conn_handle);
void kairo_ancs_on_notify(struct ble_gap_event *event);
void kairo_ancs_on_mtu(uint16_t mtu);
