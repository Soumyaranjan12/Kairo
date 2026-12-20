#include "kairo_touch.h"
#include <math.h>
#include "cheeko_board.h"
#include "driver/i2c_master.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "kairo_display.h"
#define CST810_ADDR 0x15
#define SCREEN_W 296
#define SCREEN_H 240
static const char *TAG="kairo_touch";
static i2c_master_dev_handle_t s_dev;
static float s_cal[6]={1,0,0,0,1,0};
static bool s_calibrated;
static void touch_checkpoint(const char *stage) {
 ESP_LOGI(TAG,"TOUCH CHECKPOINT t=%lld us stage=%s",(long long)esp_timer_get_time(),stage);
}
static bool raw_read(int *x,int *y) {
 if(!s_dev||!x||!y)return false;
 uint8_t reg=0x02,d[5]={0};
 if(i2c_master_transmit_receive(s_dev,&reg,1,d,sizeof(d),50)!=ESP_OK)return false;
 if((d[0]&0x0f)==0)return false;
 *x=((d[1]&0x0f)<<8)|d[2];*y=((d[3]&0x0f)<<8)|d[4];return true;
}
esp_err_t kairo_touch_init(void) {
 touch_checkpoint("device_config.begin");
 i2c_device_config_t cfg={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=CST810_ADDR,.scl_speed_hz=400000};
 touch_checkpoint("i2c_add_device.begin");
 esp_err_t err=i2c_master_bus_add_device(kairo_board_i2c_bus(),&cfg,&s_dev);
 if(err!=ESP_OK){ESP_LOGE(TAG,"CST810 add device failed: %s",esp_err_to_name(err));return err;}
 touch_checkpoint("i2c_add_device.done");
 nvs_handle_t h;
 touch_checkpoint("nvs_open.begin");
 err=nvs_open("kairo",NVS_READONLY,&h);
 touch_checkpoint("nvs_open.done");
 if(err==ESP_OK){
  size_t n=sizeof(s_cal);
  touch_checkpoint("nvs_get_blob.begin");
  err=nvs_get_blob(h,"touchcal",s_cal,&n);
  touch_checkpoint("nvs_get_blob.done");
  if(err==ESP_OK&&n==sizeof(s_cal))s_calibrated=true;
  nvs_close(h);
 } else if(err!=ESP_ERR_NVS_NOT_FOUND) {
  ESP_LOGW(TAG,"Touch calibration NVS open: %s",esp_err_to_name(err));
 }
 ESP_LOGI(TAG,"CST810 ready; affine calibration %s",s_calibrated?"loaded":"not set");
 return ESP_OK;
}
bool kairo_touch_read(int *x,int *y) {
 int rx,ry;if(!raw_read(&rx,&ry))return false;
 if(s_calibrated){*x=(int)(s_cal[0]*rx+s_cal[1]*ry+s_cal[2]+0.5f);*y=(int)(s_cal[3]*rx+s_cal[4]*ry+s_cal[5]+0.5f);}
 else {
  *x=(int)(((260.0f-(float)rx)*216.0f/222.0f)+40.0f);
  *y=(int)((((float)ry-12.0f)*180.0f/211.0f)+30.0f);
 }
 if(*x<0) *x=0;
 if(*x>=SCREEN_W) *x=SCREEN_W-1;
 if(*y<0) *y=0;
 if(*y>=SCREEN_H) *y=SCREEN_H-1;
 return true;
}
static bool solve_affine(const double rx[3],const double ry[3],const double s[3],double o[3]) {
 double d=rx[0]*(ry[1]-ry[2])-ry[0]*(rx[1]-rx[2])+(rx[1]*ry[2]-rx[2]*ry[1]);
 if(fabs(d)<1e-6)return false;
 o[0]=(s[0]*(ry[1]-ry[2])-ry[0]*(s[1]-s[2])+(s[1]*ry[2]-s[2]*ry[1]))/d;
 o[1]=(rx[0]*(s[1]-s[2])-s[0]*(rx[1]-rx[2])+(rx[1]*s[2]-rx[2]*s[1]))/d;
 o[2]=(rx[0]*(ry[1]*s[2]-ry[2]*s[1])-ry[0]*(rx[1]*s[2]-rx[2]*s[1])+s[0]*(rx[1]*ry[2]-rx[2]*ry[1]))/d;
 return true;
}
esp_err_t kairo_touch_calibrate(void) {
 const int target[3][2]={{36,32},{260,32},{148,208}};
 double rx[3],ry[3],sx[3],sy[3];
 ESP_LOGW(TAG,"Touch calibration started. Tap each red/yellow target; each point times out after 30 seconds.");
 for(int p=0;p<3;p++){
  ESP_RETURN_ON_ERROR(kairo_display_show_touch_target(target[p][0],target[p][1],p+1),TAG,"show target");
  int x,y;bool pressed=false;
  for(int t=0;t<1500;t++){if(raw_read(&x,&y)){pressed=true;break;}vTaskDelay(pdMS_TO_TICKS(20));}
  if(!pressed)return ESP_ERR_TIMEOUT;
  int64_t ax=0,ay=0;int count=0;
  for(int k=0;k<10;k++){if(raw_read(&x,&y)){ax+=x;ay+=y;count++;}vTaskDelay(pdMS_TO_TICKS(20));}
  if(!count)return ESP_ERR_INVALID_RESPONSE;
  rx[p]=(double)ax/count;ry[p]=(double)ay/count;sx[p]=target[p][0];sy[p]=target[p][1];
  while(raw_read(&x,&y))vTaskDelay(pdMS_TO_TICKS(20));
 }
 double cx[3],cy[3];if(!solve_affine(rx,ry,sx,cx)||!solve_affine(rx,ry,sy,cy))return ESP_ERR_INVALID_ARG;
 s_cal[0]=cx[0];s_cal[1]=cx[1];s_cal[2]=cx[2];s_cal[3]=cy[0];s_cal[4]=cy[1];s_cal[5]=cy[2];
 nvs_handle_t h;ESP_RETURN_ON_ERROR(nvs_open("kairo",NVS_READWRITE,&h),TAG,"open NVS");
 esp_err_t e=nvs_set_blob(h,"touchcal",s_cal,sizeof(s_cal));if(e==ESP_OK)e=nvs_commit(h);nvs_close(h);
 if(e==ESP_OK){s_calibrated=true;ESP_LOGI(TAG,"Touch affine calibration saved to NVS");}
 kairo_display_clear_touch_target();
 return e;
}
