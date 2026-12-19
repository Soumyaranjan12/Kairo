#include "kairo_touch.h"
#include "cheeko_board.h"
#include "driver/i2c_master.h"
#define CST810_ADDR 0x15
static i2c_master_dev_handle_t s_dev;
esp_err_t kairo_touch_init(void) {
 i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=CST810_ADDR,.scl_speed_hz=400000};
 return i2c_master_bus_add_device(kairo_board_i2c_bus(),&cfg,&s_dev);
}
bool kairo_touch_read(int *x,int *y) {
 if(!s_dev||!x||!y)return false;
 uint8_t reg=0x02,d[5]={0};
 if(i2c_master_transmit_receive(s_dev,&reg,1,d,sizeof(d),50)!=ESP_OK)return false;
 if((d[0]&0x0f)==0)return false;
 *x=((d[1]&0x0f)<<8)|d[2]; *y=((d[3]&0x0f)<<8)|d[4]; return true;
}
