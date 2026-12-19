#include "kairo_audio.h"
#include <math.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "cheeko_board.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#define DAC_ADDR 0x18
#define ADC_ADDR 0x40
#define RATE 16000
#define AMP_PIN 4
static i2c_master_dev_handle_t s_dac,s_adc;
static i2s_chan_handle_t s_tx,s_rx;
static bool s_ready;
static esp_err_t add_dev(uint8_t addr,i2c_master_dev_handle_t *out){
 i2c_device_config_t c={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=addr,.scl_speed_hz=400000};
 return i2c_master_bus_add_device(kairo_board_i2c_bus(),&c,out);
}
static esp_err_t wr(i2c_master_dev_handle_t d,uint8_t r,uint8_t v){uint8_t b[2]={r,v};return i2c_master_transmit(d,b,2,100);}
static esp_err_t codec_write_table(i2c_master_dev_handle_t d,const uint8_t (*r)[2],size_t n){
 for(size_t i=0;i<n;i++)ESP_RETURN_ON_ERROR(wr(d,r[i][0],r[i][1]),"kairo_audio","codec register write");
 return ESP_OK;
}
static esp_err_t init_dac(void){
 static const uint8_t r[][2]={{0x00,0x1f},{0x00,0x00},{0x00,0x80},{0x01,0x3f},{0x02,0x00},{0x03,0x10},{0x04,0x10},
 {0x05,0x00},{0x06,0x03},{0x07,0x00},{0x08,0xff},{0x09,0x0c},{0x0a,0x0c},{0x0d,0x01},{0x0e,0x02},
 {0x12,0x00},{0x13,0x10},{0x1c,0x6a},{0x31,0x00},{0x32,0xbf},{0x37,0x08}};
 vTaskDelay(pdMS_TO_TICKS(20));return codec_write_table(s_dac,r,sizeof(r)/sizeof(r[0]));
}
static esp_err_t init_adc(void){
 static const uint8_t r[][2]={{0x00,0xff},{0x00,0x41},{0x01,0x3f},{0x09,0x30},{0x0a,0x30},{0x23,0x2a},{0x22,0x0a},
 {0x20,0x0a},{0x21,0x2a},{0x08,0x00},{0x40,0x43},{0x41,0x70},{0x42,0x70},{0x07,0x20},{0x02,0xc1},{0x11,0x60},
 {0x12,0x00},{0x01,0x34},{0x06,0x00},{0x47,0x08},{0x48,0x08},{0x4b,0x00},{0x4c,0xff},{0x43,0x1a},{0x44,0x1a},
 {0x40,0x43},{0x00,0x71},{0x00,0x41}};
 return codec_write_table(s_adc,r,sizeof(r)/sizeof(r[0]));
}
esp_err_t kairo_audio_init(void){
 gpio_config_t amp={.pin_bit_mask=1ULL<<AMP_PIN,.mode=GPIO_MODE_OUTPUT};
 ESP_RETURN_ON_ERROR(gpio_config(&amp),"kairo_audio","amp GPIO");
 ESP_RETURN_ON_ERROR(gpio_set_level(AMP_PIN,0),"kairo_audio","amp mute");
 ESP_RETURN_ON_ERROR(add_dev(DAC_ADDR,&s_dac),"kairo_audio","add DAC");
 ESP_RETURN_ON_ERROR(add_dev(ADC_ADDR,&s_adc),"kairo_audio","add ADC");
 i2s_chan_config_t cc=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);cc.auto_clear=true;
 ESP_RETURN_ON_ERROR(i2s_new_channel(&cc,&s_tx,&s_rx),"kairo_audio","create I2S");
 i2s_std_config_t sc={.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(RATE),
 .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO),
 .gpio_cfg={.mclk=5,.bclk=15,.ws=16,.dout=6,.din=7,.invert_flags={0}}};
 ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_tx,&sc),"kairo_audio","TX config");
 ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_rx,&sc),"kairo_audio","RX config");
 ESP_RETURN_ON_ERROR(i2s_channel_enable(s_tx),"kairo_audio","TX enable");
 ESP_RETURN_ON_ERROR(i2s_channel_enable(s_rx),"kairo_audio","RX enable");
 ESP_RETURN_ON_ERROR(init_dac(),"kairo_audio","ES8311 init");
 ESP_RETURN_ON_ERROR(init_adc(),"kairo_audio","ES7210 init");
 s_ready=true;return ESP_OK;
}
esp_err_t kairo_audio_play_tone(uint16_t hz,uint16_t ms){
 if(!s_ready||!hz||!ms)return ESP_ERR_INVALID_STATE;
 ESP_RETURN_ON_ERROR(gpio_set_level(AMP_PIN,1),"kairo_audio","amp on");
 int total=RATE*ms/1000;int16_t b[128];size_t written=0;esp_err_t result=ESP_OK;
 for(int base=0;base<total;base+=64){
  int n=(total-base<64)?total-base:64;
  for(int i=0;i<n;i++){float t=(float)(base+i)/RATE;float env=(float)(total-base-i)/(float)total;
   int16_t v=(int16_t)(sinf(2.0f*3.14159265f*hz*t)*env*5000.0f);b[2*i]=v;b[2*i+1]=v;}
  result=i2s_channel_write(s_tx,b,n*2*sizeof(int16_t),&written,portMAX_DELAY);if(result!=ESP_OK)break;
 }
 vTaskDelay(pdMS_TO_TICKS(5));gpio_set_level(AMP_PIN,0);return result;
}
esp_err_t kairo_audio_read_mic_peak(int *peak){
 if(!s_ready||!peak)return ESP_ERR_INVALID_STATE;
 int16_t b[256];size_t n=0;ESP_RETURN_ON_ERROR(i2s_channel_read(s_rx,b,sizeof(b),&n,pdMS_TO_TICKS(50)),"kairo_audio","mic read");
 int p=0;for(size_t i=0;i<n/sizeof(int16_t);i++){int v=b[i]<0?-(int)b[i]:b[i];if(v>p)p=v;}*peak=p;return ESP_OK;
}
