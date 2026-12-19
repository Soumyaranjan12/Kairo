#include "kairo_buttons.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
esp_err_t kairo_buttons_init(void) {
 const uint64_t mask=(1ULL<<0)|(1ULL<<3)|(1ULL<<37)|(1ULL<<39)|(1ULL<<40);
 const gpio_config_t cfg={.pin_bit_mask=mask,.mode=GPIO_MODE_INPUT,.pull_up_en=GPIO_PULLUP_DISABLE,
 .pull_down_en=GPIO_PULLDOWN_DISABLE,.intr_type=GPIO_INTR_DISABLE};
 return gpio_config(&cfg);
}
void kairo_buttons_read(kairo_buttons_state_t *s) {
 if(!s)return;
 s->boot=gpio_get_level(0)==0; s->power=gpio_get_level(3)==1;
 s->volume_down=gpio_get_level(39)==0; s->volume_up=gpio_get_level(40)==0;
 s->charging=gpio_get_level(37)!=0;
}

void kairo_buttons_power_off(void) {
 ESP_LOGW("kairo_power","Power-off requested; muting amplifier and blanking display");
 gpio_set_level(4,0);
 gpio_set_level(13,0);
 vTaskDelay(pdMS_TO_TICKS(150));
 // GPIO2 high is the board's power-off latch signal. Keep low during normal operation.
 gpio_set_level(2,1);
 for(;;) vTaskDelay(portMAX_DELAY);
}
