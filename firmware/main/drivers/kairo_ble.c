#include "kairo_ble.h"
#include <string.h>
#include "esp_log.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
static const char *TAG="kairo_ble";
static uint8_t s_addr_type;
static uint16_t s_info_handle,s_status_handle;
static const char s_info[]="{\"protocol\":1,\"model\":\"Cheeko Gotchi\",\"hardware\":\"v1.2\",\"firmware\":\"0.3.0-dev\"}";
static const char s_status[]="{\"state\":\"bringup\",\"display\":\"initialized-if-present\",\"management\":\"discovery-only\"}";
static const ble_uuid128_t s_service_uuid=BLE_UUID128_INIT(0x01,0x00,0x3a,0x4b,0x2f,0x6b,0x61,0x9c,0x5d,0x4a,0x2e,0x8b,0x01,0x00,0x4a,0x7d);
static const ble_uuid128_t s_info_uuid=BLE_UUID128_INIT(0x01,0x00,0x3a,0x4b,0x2f,0x6b,0x61,0x9c,0x5d,0x4a,0x2e,0x8b,0x02,0x00,0x4a,0x7d);
static const ble_uuid128_t s_status_uuid=BLE_UUID128_INIT(0x01,0x00,0x3a,0x4b,0x2f,0x6b,0x61,0x9c,0x5d,0x4a,0x2e,0x8b,0x03,0x00,0x4a,0x7d);
static int access_cb(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg) {
 (void)attr;
 const char *value=(const char *)arg;
 struct ble_gap_conn_desc desc;
 if(ble_gap_conn_find(conn,&desc)!=0 || !desc.sec_state.encrypted)return BLE_ATT_ERR_INSUFFICIENT_AUTHEN;
 if(ctxt->op!=BLE_GATT_ACCESS_OP_READ_CHR)return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
 return os_mbuf_append(ctxt->om,value,strlen(value))==0?0:BLE_ATT_ERR_INSUFFICIENT_RES;
}
static const struct ble_gatt_svc_def s_svcs[]={
 {.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&s_service_uuid.u,.characteristics=(struct ble_gatt_chr_def[]){
  {.uuid=&s_info_uuid.u,.access_cb=access_cb,.arg=(void *)s_info,.flags=BLE_GATT_CHR_F_READ_ENC,.val_handle=&s_info_handle},
  {.uuid=&s_status_uuid.u,.access_cb=access_cb,.arg=(void *)s_status,.flags=BLE_GATT_CHR_F_READ_ENC,.val_handle=&s_status_handle},
  {0}}},
 {0}
};
static void advertise(void) {
 struct ble_hs_adv_fields f={0}; const char *name="Kairo-Cheeko";
 f.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP;
 f.name=(const uint8_t *)name;f.name_len=strlen(name);f.name_is_complete=1;
 f.uuids128=(ble_uuid128_t *)&s_service_uuid;f.num_uuids128=1;f.uuids128_is_complete=1;
 int rc=ble_gap_adv_set_fields(&f);if(rc){ESP_LOGE(TAG,"adv fields: %d",rc);return;}
 struct ble_gap_adv_params p={.conn_mode=BLE_GAP_CONN_MODE_UND,.disc_mode=BLE_GAP_DISC_MODE_GEN};
 rc=ble_gap_adv_start(s_addr_type,NULL,BLE_HS_FOREVER,&p,NULL,NULL);
 if(rc)ESP_LOGE(TAG,"adv start: %d",rc);else ESP_LOGI(TAG,"Advertising Kairo discovery service");
}
static void on_sync(void){int rc=ble_hs_id_infer_auto(0,&s_addr_type);if(rc==0)advertise();else ESP_LOGE(TAG,"identity: %d",rc);}
static void host_task(void *arg){(void)arg;nimble_port_run();nimble_port_freertos_deinit();}
esp_err_t kairo_ble_init(void) {
 esp_err_t e=nimble_port_init();if(e!=ESP_OK)return e;
 ble_svc_gap_init();ble_svc_gatt_init();
 ble_svc_gap_device_name_set("Kairo-Cheeko");
 ble_hs_cfg.sm_bonding=1;ble_hs_cfg.sm_sc=1;ble_hs_cfg.sm_mitm=0;ble_hs_cfg.sm_io_cap=BLE_SM_IO_CAP_NO_IO;
 ble_hs_cfg.sync_cb=on_sync;
 int rc=ble_gatts_count_cfg(s_svcs);if(rc)return ESP_FAIL;
 rc=ble_gatts_add_svcs(s_svcs);if(rc)return ESP_FAIL;
 nimble_port_freertos_init(host_task);
 ESP_LOGI(TAG,"BLE discovery service initialized; encrypted reads only");
 return ESP_OK;
}
