#include "kairo_ble.h"
#include "kairo_ancs.h"
#include <stdio.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "runtime/kairo_runtime.h"
#include "network/kairo_network.h"
#include "driver/gpio.h"
#include <string.h>
#include <sys/time.h>
#include "esp_log.h"
#include "esp_check.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "os/os_mbuf.h"
static const char *TAG="kairo_ble";
static uint8_t s_addr_type;
static uint16_t s_info_handle,s_status_handle,s_response_handle;
static uint16_t s_conn=BLE_HS_CONN_HANDLE_NONE;
static bool s_notify_enabled;
static volatile bool s_app_busy;
static volatile bool s_wifi_busy;
static const char s_info[]="{\"protocol\":1,\"model\":\"Cheeko Gotchi\",\"hardware\":\"v1.2\",\"firmware\":\"0.5.0-wasm\"}";
static const char s_status[]="{\"state\":\"bringup\",\"display\":\"JD9853-driver\",\"touch\":\"CST810-driver\",\"motion\":\"LIS2DH12-driver\",\"audio\":\"available-on-demand\",\"battery_available\":false,\"battery_percent\":null,\"battery_mv\":null}";
static const ble_uuid128_t svc_uuid=BLE_UUID128_INIT(0x01,0x00,0x3a,0x4b,0x2f,0x6b,0x61,0x9c,0x5d,0x4a,0x2e,0x8b,0x01,0x00,0x4a,0x7d);
static const ble_uuid128_t info_uuid=BLE_UUID128_INIT(0x01,0x00,0x3a,0x4b,0x2f,0x6b,0x61,0x9c,0x5d,0x4a,0x2e,0x8b,0x02,0x00,0x4a,0x7d);
static const ble_uuid128_t status_uuid=BLE_UUID128_INIT(0x01,0x00,0x3a,0x4b,0x2f,0x6b,0x61,0x9c,0x5d,0x4a,0x2e,0x8b,0x03,0x00,0x4a,0x7d);
static const ble_uuid128_t command_uuid=BLE_UUID128_INIT(0x01,0x00,0x3a,0x4b,0x2f,0x6b,0x61,0x9c,0x5d,0x4a,0x2e,0x8b,0x04,0x00,0x4a,0x7d);
static const ble_uuid128_t response_uuid=BLE_UUID128_INIT(0x01,0x00,0x3a,0x4b,0x2f,0x6b,0x61,0x9c,0x5d,0x4a,0x2e,0x8b,0x05,0x00,0x4a,0x7d);
static void app_task(void *arg){
 char *app_id=(char *)arg;esp_err_t e=kairo_runtime_run_app(app_id);
 ESP_LOGI(TAG,"App %s finished: %s",app_id,esp_err_to_name(e));free(app_id);s_app_busy=false;vTaskDelete(NULL);
}
static bool valid_app_id(const char *id,size_t n){
 if(n==0||n>32)return false;
 for(size_t i=0;i<n;i++){char c=id[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return false;}
 return true;
}
typedef struct { char ssid[33]; char password[65]; } wifi_credentials_t;
static void wifi_task(void *arg){
 wifi_credentials_t *c=(wifi_credentials_t *)arg;
 esp_err_t e=kairo_network_set_credentials(c->ssid,c->password);
 ESP_LOGI(TAG,"Wi-Fi provisioning result: %s",esp_err_to_name(e));
 free(c);s_wifi_busy=false;vTaskDelete(NULL);
}
static int notify_response(uint16_t conn,uint8_t opcode,uint16_t req,const char *payload) {
 if(!s_notify_enabled||conn==BLE_HS_CONN_HANDLE_NONE)return BLE_HS_ENOTCONN;
 uint8_t frame[220];size_t n=strlen(payload);if(n>210)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
 frame[0]=1;frame[1]=(uint8_t)(opcode|0x80);frame[2]=req&0xff;frame[3]=req>>8;frame[4]=n&0xff;frame[5]=n>>8;memcpy(&frame[6],payload,n);
 struct os_mbuf *om=ble_hs_mbuf_from_flat(frame,n+6);if(!om)return BLE_ATT_ERR_INSUFFICIENT_RES;
 return ble_gatts_notify_custom(conn,s_response_handle,om);
}
static int access_info(uint16_t conn,struct ble_gatt_access_ctxt *ctxt,const char *value) {
 struct ble_gap_conn_desc d;if(ble_gap_conn_find(conn,&d)!=0||!d.sec_state.encrypted)return BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
 if(ctxt->op!=BLE_GATT_ACCESS_OP_READ_CHR)return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
 return os_mbuf_append(ctxt->om,value,strlen(value))==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
}
static int gap_event(struct ble_gap_event *ev,void *arg);
static int access_cb(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg) {
 (void)attr;
 if(arg==(void *)s_info)return access_info(conn,ctxt,s_info);
 if(arg==(void *)s_status)return access_info(conn,ctxt,s_status);
 struct ble_gap_conn_desc d;if(ble_gap_conn_find(conn,&d)!=0||!d.sec_state.encrypted)return BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
 if(ctxt->op!=BLE_GATT_ACCESS_OP_WRITE_CHR)return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
 uint8_t frame[110];uint16_t len=0;
 if(OS_MBUF_PKTLEN(ctxt->om)<6||ble_hs_mbuf_to_flat(ctxt->om,frame,sizeof(frame),&len)!=0||len<6)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
 uint16_t payload=(uint16_t)frame[4]|((uint16_t)frame[5]<<8);
 if(frame[0]!=1||payload!=len-6||payload>96)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
 uint16_t req=(uint16_t)frame[2]|((uint16_t)frame[3]<<8);
 const char *out=NULL;char response[210];
 switch(frame[1]){
  case 1: if(payload)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;out="{\"ok\":true,\"op\":\"ping\"}";break;
  case 2: if(payload)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;out=s_info;break;
  case 3: if(payload)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;out=s_status;break;
  case 4:
   if(payload)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
   if(kairo_runtime_list_apps(response,sizeof(response))!=ESP_OK)snprintf(response,sizeof(response),"{\"apps\":[]}");
   out=response;break;
  case 5:{
   if(payload>32||!valid_app_id((const char *)&frame[6],payload))return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
   if(s_app_busy){out="{\"accepted\":false,\"reason\":\"busy\"}";break;}
   char *id=malloc(payload+1);if(!id)return BLE_ATT_ERR_INSUFFICIENT_RES;
   memcpy(id,&frame[6],payload);id[payload]='\0';s_app_busy=true;
   if(xTaskCreate(app_task,"kairo_app",8192,id,5,NULL)!=pdPASS){s_app_busy=false;free(id);return BLE_ATT_ERR_INSUFFICIENT_RES;}
   out="{\"accepted\":true}";break;
  }
  case 6:{
   if(payload<2)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
   uint8_t sl=frame[6],pl=frame[7];
   if(sl==0||sl>32||pl>64||payload!=(uint16_t)(2+sl+pl))return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
   if(gpio_get_level(0)!=0)return BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
   if(s_wifi_busy){out="{\"accepted\":false,\"reason\":\"busy\"}";break;}
   wifi_credentials_t *c=calloc(1,sizeof(*c));if(!c)return BLE_ATT_ERR_INSUFFICIENT_RES;
   memcpy(c->ssid,&frame[8],sl);memcpy(c->password,&frame[8+sl],pl);s_wifi_busy=true;
   if(xTaskCreate(wifi_task,"kairo_wifi",6144,c,5,NULL)!=pdPASS){s_wifi_busy=false;free(c);return BLE_ATT_ERR_INSUFFICIENT_RES;}
   out="{\"accepted\":true,\"operation\":\"wifi_connect\"}";break;
  }
  case 7:
   if(payload)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
   if(kairo_network_status_json(response,sizeof(response))!=ESP_OK)snprintf(response,sizeof(response),"{\"wifi\":\"unknown\"}");
   out=response;break;
  case 8:{
   if(payload!=4)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
   uint32_t epoch=(uint32_t)frame[6]|((uint32_t)frame[7]<<8)|((uint32_t)frame[8]<<16)|((uint32_t)frame[9]<<24);
   if(epoch<1704067200U||epoch>4102444800U)return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
   struct timeval tv={.tv_sec=(time_t)epoch,.tv_usec=0};
   if(settimeofday(&tv,NULL)!=0)return BLE_ATT_ERR_UNLIKELY;
   out="{\"ok\":true,\"op\":\"time_sync\"}";break;
  }
  default:return BLE_ATT_ERR_UNLIKELY;
 }
 int rc=notify_response(conn,frame[1],req,out);
 ESP_LOGI(TAG,"Protocol request opcode=%u request=%u notify_rc=%d",frame[1],req,rc);
 return 0;
}
static const struct ble_gatt_svc_def svcs[]={
 {.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&svc_uuid.u,.characteristics=(struct ble_gatt_chr_def[]){
  {.uuid=&info_uuid.u,.access_cb=access_cb,.arg=(void *)s_info,.flags=BLE_GATT_CHR_F_READ_ENC,.val_handle=&s_info_handle},
  {.uuid=&status_uuid.u,.access_cb=access_cb,.arg=(void *)s_status,.flags=BLE_GATT_CHR_F_READ_ENC,.val_handle=&s_status_handle},
  {.uuid=&command_uuid.u,.access_cb=access_cb,.flags=BLE_GATT_CHR_F_WRITE_ENC},
  {.uuid=&response_uuid.u,.flags=BLE_GATT_CHR_F_NOTIFY,.val_handle=&s_response_handle},
  {0}}},
 {0}
};
static void advertise(void) {
 struct ble_hs_adv_fields f={0};const char *name="Kairo-Cheeko";
 f.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP;f.name=(const uint8_t *)name;f.name_len=strlen(name);f.name_is_complete=1;
 f.uuids128=(ble_uuid128_t *)&svc_uuid;f.num_uuids128=1;f.uuids128_is_complete=1;
 int rc=ble_gap_adv_set_fields(&f);if(rc){ESP_LOGE(TAG,"adv fields: %d",rc);return;}
 struct ble_gap_adv_params p={.conn_mode=BLE_GAP_CONN_MODE_UND,.disc_mode=BLE_GAP_DISC_MODE_GEN};
 rc=ble_gap_adv_start(s_addr_type,NULL,BLE_HS_FOREVER,&p,gap_event,NULL);
 if(rc)ESP_LOGE(TAG,"adv start: %d",rc);else ESP_LOGI(TAG,"Advertising Kairo BLE v1 discovery");
}
static int gap_event(struct ble_gap_event *ev,void *arg) {
 (void)arg;
 switch(ev->type){
 case BLE_GAP_EVENT_CONNECT:
  if(ev->connect.status==0){s_conn=ev->connect.conn_handle;ESP_LOGI(TAG,"BLE connected; initiating encrypted pairing");ble_gap_security_initiate(s_conn);}
  else { advertise(); }
  break;
 case BLE_GAP_EVENT_DISCONNECT:
  ESP_LOGI(TAG,"BLE disconnected reason=%d",ev->disconnect.reason);s_conn=BLE_HS_CONN_HANDLE_NONE;s_notify_enabled=false;advertise();break;
 case BLE_GAP_EVENT_SUBSCRIBE:
  if(ev->subscribe.attr_handle==s_response_handle){s_notify_enabled=ev->subscribe.cur_notify;ESP_LOGI(TAG,"BLE response notifications %s",s_notify_enabled?"enabled":"disabled");}break;
 case BLE_GAP_EVENT_ENC_CHANGE:
  ESP_LOGI(TAG,"BLE encryption status=%d",ev->enc_change.status);
  if(ev->enc_change.status==0)kairo_ancs_start(ev->enc_change.conn_handle);
  break;
 case BLE_GAP_EVENT_NOTIFY_RX:
  kairo_ancs_on_notify(ev);
  break;
 case BLE_GAP_EVENT_MTU:
  kairo_ancs_on_mtu(ev->mtu.value);
  break;
 default:break;
 }
 return 0;
}
static void on_sync(void){int rc=ble_hs_id_infer_auto(0,&s_addr_type);if(rc==0)advertise();else ESP_LOGE(TAG,"identity: %d",rc);}
static void host_task(void *arg){(void)arg;nimble_port_run();nimble_port_freertos_deinit();}
esp_err_t kairo_ble_init(void) {
 ESP_RETURN_ON_ERROR(nimble_port_init(),TAG,"NimBLE init");
 ble_svc_gap_init();ble_svc_gatt_init();ble_svc_gap_device_name_set("Kairo-Cheeko");
 ble_hs_cfg.sm_bonding=1;ble_hs_cfg.sm_sc=1;ble_hs_cfg.sm_mitm=0;ble_hs_cfg.sm_io_cap=BLE_SM_IO_CAP_NO_IO;
 ble_hs_cfg.sync_cb=on_sync;
 int rc=ble_gatts_count_cfg(svcs);if(rc)return ESP_FAIL;rc=ble_gatts_add_svcs(svcs);if(rc)return ESP_FAIL;
 nimble_port_freertos_init(host_task);ESP_LOGI(TAG,"BLE discovery + encrypted ping/info/status protocol initialized");return ESP_OK;
}
