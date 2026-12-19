#include "kairo_accel.h"
#include "cheeko_board.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#define LIS2DH12_ADDR 0x19
static i2c_master_dev_handle_t s_dev;
static esp_err_t wr(uint8_t r,uint8_t v){uint8_t b[2]={r,v};return i2c_master_transmit(s_dev,b,2,50);}
esp_err_t kairo_accel_init(void) {
 i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=LIS2DH12_ADDR,.scl_speed_hz=400000};
 ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(kairo_board_i2c_bus(),&cfg,&s_dev),"kairo_accel","add device");
 uint8_t reg=0x0f,who=0;
 ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(s_dev,&reg,1,&who,1,50),"kairo_accel","WHO_AM_I");
 if(who!=0x33)return ESP_ERR_NOT_FOUND;
 ESP_RETURN_ON_ERROR(wr(0x20,0x57),"kairo_accel","enable XYZ");
 ESP_RETURN_ON_ERROR(wr(0x23,0x88),"kairo_accel","high resolution");
 return ESP_OK;
}
esp_err_t kairo_accel_read(int16_t *x,int16_t *y,int16_t *z) {
 if(!s_dev||!x||!y||!z)return ESP_ERR_INVALID_ARG;
 uint8_t reg=0x28|0x80,b[6]={0};
 ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(s_dev,&reg,1,b,6,50),"kairo_accel","sample read");
 *x=(int16_t)((uint16_t)b[1]<<8|b[0])>>4; *y=(int16_t)((uint16_t)b[3]<<8|b[2])>>4;
 *z=(int16_t)((uint16_t)b[5]<<8|b[4])>>4; return ESP_OK;
}
