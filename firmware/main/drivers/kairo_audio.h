#pragma once
#include <stdint.h>
#include "esp_err.h"
esp_err_t kairo_audio_init(void);
esp_err_t kairo_audio_play_tone(uint16_t frequency_hz,uint16_t duration_ms);
esp_err_t kairo_audio_read_mic_peak(int *peak);
