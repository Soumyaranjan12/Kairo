/*
 * Kairo ANCS client integration.
 * Apple Notification Center Service UUIDs follow Apple's public ANCS specification.
 */
#include "kairo_ancs.h"
#include <string.h>
#include <inttypes.h>
#include "esp_log.h"
#include "kairo_display.h"
#include "esp_timer.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "os/os_mbuf.h"
#define ANCS_BUFFER_SIZE 1024
static const char *TAG="kairo_ancs";
static uint16_t s_conn=BLE_HS_CONN_HANDLE_NONE,s_service_end;
static uint16_t s_notification_handle,s_control_handle,s_data_handle;
static uint16_t s_mtu=23;
static uint8_t s_data[ANCS_BUFFER_SIZE];
static size_t s_data_len;
static esp_timer_handle_t s_flush_timer;
static const ble_uuid128_t s_service=BLE_UUID128_INIT(0xD0,0x00,0x2D,0x12,0x1E,0x4B,0x0F,0xA4,0x99,0x4E,0xCE,0xB5,0x31,0xF4,0x05,0x79);
static const ble_uuid128_t s_notification=BLE_UUID128_INIT(0xBD,0x1D,0xA2,0x99,0xE6,0x25,0x58,0x8C,0xD9,0x42,0x01,0x63,0x0D,0x12,0xBF,0x9F);
static const ble_uuid128_t s_control=BLE_UUID128_INIT(0xD9,0xD9,0xAA,0xFD,0xBD,0x9B,0x21,0x98,0xA8,0x49,0xE1,0x45,0xF3,0xD8,0xD1,0x69);
static const ble_uuid128_t s_data_uuid=BLE_UUID128_INIT(0xFB,0x7B,0x7C,0xCE,0x6A,0xB3,0x44,0xBE,0xB5,0x4B,0xD6,0x24,0xE9,0xC6,0xEA,0x22);
static int subscribe_done(uint16_t conn,const struct ble_gatt_error *err,struct ble_gatt_attr *attr,void *arg){
 (void)attr;(void)arg;ESP_LOGI(TAG,"ANCS CCCD write conn=%u status=%d",conn,err->status);return 0;
}
static int descriptor_cb(uint16_t conn,const struct ble_gatt_error *err,uint16_t value_handle,const struct ble_gatt_dsc *dsc,void *arg){
 (void)value_handle;(void)arg;
 if(err->status!=0)return err->status;
 if(!dsc)return 0;
 if(ble_uuid_cmp(&dsc->uuid.u,BLE_UUID16_DECLARE(BLE_GATT_DSC_CLT_CFG_UUID16))==0){
  const uint8_t enable[2]={1,0};
  int rc=ble_gattc_write_flat(conn,dsc->handle,enable,sizeof(enable),subscribe_done,NULL);
  if(rc)ESP_LOGE(TAG,"ANCS subscribe failed rc=%d",rc);
  return rc;
 }
 return 0;
}
static void request_attributes(uint32_t uid){
 if(s_control_handle==0||s_conn==BLE_HS_CONN_HANDLE_NONE)return;
 uint8_t cmd[16];size_t n=0;cmd[n++]=0;
 cmd[n++]=(uint8_t)uid;cmd[n++]=(uint8_t)(uid>>8);cmd[n++]=(uint8_t)(uid>>16);cmd[n++]=(uint8_t)(uid>>24);
 cmd[n++]=0; // app identifier
 cmd[n++]=1;cmd[n++]=64;cmd[n++]=0; // title
 cmd[n++]=2;cmd[n++]=64;cmd[n++]=0; // subtitle
 cmd[n++]=3;cmd[n++]=128;cmd[n++]=0; // message
 cmd[n++]=5; // date
 int rc=ble_gattc_write_flat(s_conn,s_control_handle,cmd,n,NULL,NULL);
 if(rc)ESP_LOGW(TAG,"ANCS attribute request failed rc=%d",rc);
}
static void flush_data(void *arg){
 (void)arg;
 if(s_data_len<5){s_data_len=0;return;}
 if(s_data[0]!=0){ESP_LOGI(TAG,"ANCS data source command=%u",s_data[0]);s_data_len=0;return;}
 char app[64]={0},title[96]={0},subtitle[64]={0},message[160]={0};
 size_t p=5;
 while(p+3<=s_data_len){
  uint8_t id=s_data[p];uint16_t n=(uint16_t)s_data[p+1]|((uint16_t)s_data[p+2]<<8);p+=3;
  if(n>s_data_len-p){ESP_LOGW(TAG,"ANCS attribute truncated");break;}
  char *dst=NULL;size_t cap=0;
  if(id==0){dst=app;cap=sizeof(app);}
  else if(id==1){dst=title;cap=sizeof(title);}
  else if(id==2){dst=subtitle;cap=sizeof(subtitle);}
  else if(id==3){dst=message;cap=sizeof(message);}
  if(dst&&cap){size_t take=n<cap-1?n:cap-1;memcpy(dst,&s_data[p],take);dst[take]='\0';}
  p+=n;
 }
 if(subtitle[0]&&message[0]){
  size_t used=strlen(message);if(used<sizeof(message)-3){message[used]=' ';message[used+1]='-';message[used+2]=' ';message[used+3]='\0';}
 }
 ESP_LOGI(TAG,"Notification app=%s title=%s",app,title);
 kairo_display_show_notification(app,title,message[0]?message:subtitle);
 s_data_len=0;
}

static int chr_cb(uint16_t conn,const struct ble_gatt_error *err,const struct ble_gatt_chr *chr,void *arg){
 (void)arg;if(err->status!=0)return err->status;if(!chr)return 0;
 if((chr->properties&BLE_GATT_CHR_PROP_NOTIFY)&&ble_uuid_cmp(&chr->uuid.u,&s_notification.u)==0){
  s_notification_handle=chr->val_handle;
  return ble_gattc_disc_all_dscs(conn,chr->val_handle,s_service_end,descriptor_cb,NULL);
 }
 if((chr->properties&BLE_GATT_CHR_PROP_NOTIFY)&&ble_uuid_cmp(&chr->uuid.u,&s_data_uuid.u)==0){
  s_data_handle=chr->val_handle;
  return ble_gattc_disc_all_dscs(conn,chr->val_handle,s_service_end,descriptor_cb,NULL);
 }
 if((chr->properties&BLE_GATT_CHR_PROP_WRITE)&&ble_uuid_cmp(&chr->uuid.u,&s_control.u)==0){
  s_control_handle=chr->val_handle;ESP_LOGI(TAG,"ANCS control point discovered");
 }
 return 0;
}
static int svc_cb(uint16_t conn,const struct ble_gatt_error *err,const struct ble_gatt_svc *svc,void *arg){
 (void)arg;if(err->status!=0)return err->status;
 if(!svc){ESP_LOGI(TAG,"ANCS service not published by peer");return 0;}
 s_service_end=svc->end_handle;
 ESP_LOGI(TAG,"ANCS service discovered; discovering characteristics");
 return ble_gattc_disc_all_chrs(conn,svc->start_handle,svc->end_handle,chr_cb,NULL);
}
void kairo_ancs_start(uint16_t conn){
 s_conn=conn;s_notification_handle=0;s_control_handle=0;s_data_handle=0;s_data_len=0;
 if(!s_flush_timer){const esp_timer_create_args_t a={.callback=flush_data,.name="ancs_flush"};esp_timer_create(&a,&s_flush_timer);}
 int rc=ble_gattc_disc_svc_by_uuid(conn,&s_service.u,svc_cb,NULL);
 if(rc)ESP_LOGW(TAG,"ANCS service discovery could not start rc=%d",rc);
 else ESP_LOGI(TAG,"Searching paired peer for ANCS");
}
void kairo_ancs_on_mtu(uint16_t mtu){if(mtu>=23){s_mtu=mtu;ESP_LOGI(TAG,"ANCS MTU=%u",s_mtu);}}
void kairo_ancs_on_notify(struct ble_gap_event *ev){
 if(!ev||ev->type!=BLE_GAP_EVENT_NOTIFY_RX||!ev->notify_rx.om)return;
 const uint8_t *p=ev->notify_rx.om->om_data;size_t n=ev->notify_rx.om->om_len;
 if(ev->notify_rx.attr_handle==s_notification_handle){
  if(n<8)return;
  uint32_t uid=(uint32_t)p[4]|((uint32_t)p[5]<<8)|((uint32_t)p[6]<<16)|((uint32_t)p[7]<<24);
  ESP_LOGI(TAG,"ANCS notification event=%u category=%u count=%u uid=%" PRIu32,p[0],p[2],p[3],uid);
  if(p[0]==0||p[0]==1)request_attributes(uid);
 }else if(ev->notify_rx.attr_handle==s_data_handle){
  if(n>ANCS_BUFFER_SIZE-s_data_len){ESP_LOGW(TAG,"ANCS response overflow; dropping partial message");s_data_len=0;return;}
  memcpy(s_data+s_data_len,p,n);s_data_len+=n;
  if(s_flush_timer){esp_timer_stop(s_flush_timer);esp_timer_start_once(s_flush_timer,350000);}
 }
}
