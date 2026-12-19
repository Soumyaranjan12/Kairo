#include <inttypes.h>
#include "esp_chip_info.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_ota_ops.h"
#include "esp_idf_version.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/FreeRTOS.h"
#include "cheeko_board.h"
#include "drivers/kairo_display.h"
#include "drivers/kairo_touch.h"
#include "drivers/kairo_accel.h"
#include "drivers/kairo_buttons.h"
#include "drivers/kairo_audio.h"
#include "drivers/kairo_ble.h"
#include "runtime/kairo_runtime.h"
#include "network/kairo_network.h"
#define KAIRO_VERSION "0.4.0-dev"
static const char *TAG="kairo";
void app_main(void) {
 esp_chip_info_t chip;esp_chip_info(&chip);
 ESP_LOGI(TAG,"Kairo %s | Cheeko Gotchi v1.2 | ESP-IDF %s",KAIRO_VERSION,esp_get_idf_version());
 ESP_LOGI(TAG,"ESP32-S3 cores=%d rev=%d free_heap=%" PRIu32,chip.cores,chip.revision,esp_get_free_heap_size());
 esp_err_t n=nvs_flash_init();if(n==ESP_ERR_NVS_NO_FREE_PAGES||n==ESP_ERR_NVS_NEW_VERSION_FOUND){ESP_ERROR_CHECK(nvs_flash_erase());n=nvs_flash_init();}ESP_ERROR_CHECK(n);
 ESP_ERROR_CHECK(kairo_board_init());
 esp_err_t net_err=kairo_network_init();if(net_err!=ESP_OK)ESP_LOGW(TAG,"Network: %s",esp_err_to_name(net_err));
 esp_err_t e=kairo_display_init();if(e!=ESP_OK)ESP_LOGE(TAG,"Display: %s",esp_err_to_name(e));
 e=kairo_buttons_init();if(e!=ESP_OK)ESP_LOGW(TAG,"Buttons: %s",esp_err_to_name(e));
 e=kairo_touch_init();if(e!=ESP_OK)ESP_LOGW(TAG,"Touch: %s",esp_err_to_name(e));
 e=kairo_display_attach_touch();if(e!=ESP_OK)ESP_LOGW(TAG,"Touch UI: %s",esp_err_to_name(e));
 kairo_buttons_state_t initial={0};kairo_buttons_read(&initial);
 if(initial.boot){e=kairo_touch_calibrate();if(e!=ESP_OK)ESP_LOGW(TAG,"Touch calibration: %s",esp_err_to_name(e));}
 e=kairo_accel_init();if(e!=ESP_OK)ESP_LOGW(TAG,"Accelerometer: %s",esp_err_to_name(e));
 e=kairo_audio_init();if(e==ESP_OK){ESP_LOGI(TAG,"Audio ready");kairo_audio_play_tone(880,70);}else ESP_LOGW(TAG,"Audio: %s",esp_err_to_name(e));
 e=kairo_ble_init();if(e!=ESP_OK)ESP_LOGW(TAG,"BLE: %s",esp_err_to_name(e));
 TickType_t last=xTaskGetTickCount();
 unsigned power_hold_ticks=0;
 for(;;){
  int x,y;if(kairo_touch_read(&x,&y))ESP_LOGI(TAG,"Touch screen=%d,%d",x,y);
  int16_t ax=0,ay=0,az=0;if(kairo_accel_read(&ax,&ay,&az)==ESP_OK)ESP_LOGD(TAG,"Accel=%d,%d,%d",ax,ay,az);
  kairo_buttons_state_t b={0};kairo_buttons_read(&b);
 if(b.power){if(power_hold_ticks<60)power_hold_ticks++;}else power_hold_ticks=0;
 if(power_hold_ticks>=60)kairo_buttons_power_off();
  if(b.boot||b.power||b.volume_down||b.volume_up)ESP_LOGI(TAG,"Buttons boot=%d power=%d vol-=%d vol+=%d",b.boot,b.power,b.volume_down,b.volume_up);
  int peak=0;if(kairo_audio_read_mic_peak(&peak)==ESP_OK)ESP_LOGD(TAG,"Mic peak=%d",peak);
  vTaskDelayUntil(&last,pdMS_TO_TICKS(50));
 }
}
