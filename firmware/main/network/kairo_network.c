#include "kairo_network.h"
#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "nvs_flash.h"
static const char *TAG="kairo_network";
static esp_netif_t *s_netif;
static bool s_initialized,s_connected;
static unsigned s_retries;
static void event_handler(void *arg,esp_event_base_t base,int32_t id,void *data){
 (void)arg;
 if(base==WIFI_EVENT&&id==WIFI_EVENT_STA_DISCONNECTED){
  s_connected=false;
  if(s_retries<10){s_retries++;esp_wifi_connect();}else ESP_LOGW(TAG,"Wi-Fi retry limit reached");
 }else if(base==IP_EVENT&&id==IP_EVENT_STA_GOT_IP){
  ip_event_got_ip_t *event=(ip_event_got_ip_t *)data;s_connected=true;s_retries=0;
  ESP_LOGI(TAG,"Wi-Fi connected; IP=" IPSTR,IP2STR(&event->ip_info.ip));
 }else if(base==WIFI_EVENT&&id==WIFI_EVENT_STA_CONNECTED){ESP_LOGI(TAG,"Wi-Fi link established");}
}
esp_err_t kairo_network_init(void){
 if(s_initialized)return ESP_OK;
 esp_err_t e=esp_netif_init();if(e!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return e;
 e=esp_event_loop_create_default();if(e!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return e;
 s_netif=esp_netif_create_default_wifi_sta();if(!s_netif)return ESP_FAIL;
 wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();ESP_RETURN_ON_ERROR(esp_wifi_init(&cfg),TAG,"Wi-Fi init");
 ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM),TAG,"Wi-Fi storage");
 ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA),TAG,"Wi-Fi mode");
 ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,event_handler,NULL),TAG,"Wi-Fi events");
 ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,event_handler,NULL),TAG,"IP events");
 ESP_RETURN_ON_ERROR(esp_wifi_start(),TAG,"Wi-Fi start");
 s_initialized=true;
 char ssid[33]={0},pass[65]={0};nvs_handle_t h;
 if(nvs_open("kairo",NVS_READONLY,&h)==ESP_OK){
  size_t sn=sizeof(ssid),pn=sizeof(pass);
  esp_err_t se=nvs_get_str(h,"wifi_ssid",ssid,&sn),pe=nvs_get_str(h,"wifi_pass",pass,&pn);
  nvs_close(h);
  if(se==ESP_OK&&pe==ESP_OK&&ssid[0]){
   wifi_config_t w={0};strncpy((char *)w.sta.ssid,ssid,sizeof(w.sta.ssid)-1);
   strncpy((char *)w.sta.password,pass,sizeof(w.sta.password)-1);
   ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA,&w),TAG,"restore Wi-Fi credentials");
   ESP_RETURN_ON_ERROR(esp_wifi_connect(),TAG,"connect stored Wi-Fi");
  }else ESP_LOGI(TAG,"No saved Wi-Fi credentials");
 }else ESP_LOGI(TAG,"No saved Wi-Fi credentials");
 return ESP_OK;
}
esp_err_t kairo_network_set_credentials(const char *ssid,const char *password){
 if(!ssid||!password)return ESP_ERR_INVALID_ARG;
 size_t sn=strlen(ssid),pn=strlen(password);if(sn==0||sn>32||pn>64)return ESP_ERR_INVALID_SIZE;
 nvs_handle_t h;ESP_RETURN_ON_ERROR(nvs_open("kairo",NVS_READWRITE,&h),TAG,"open NVS");
 esp_err_t e=nvs_set_str(h,"wifi_ssid",ssid);if(e==ESP_OK)e=nvs_set_str(h,"wifi_pass",password);
 if(e==ESP_OK)e=nvs_commit(h);nvs_close(h);if(e!=ESP_OK)return e;
 if(!s_initialized){e=kairo_network_init();if(e!=ESP_OK)return e;}
 ESP_RETURN_ON_ERROR(esp_wifi_disconnect(),TAG,"disconnect previous AP");
 wifi_config_t w={0};memcpy(w.sta.ssid,ssid,sn);memcpy(w.sta.password,password,pn);
 ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA,&w),TAG,"set Wi-Fi credentials");
 s_retries=0;return esp_wifi_connect();
}
esp_err_t kairo_network_status_json(char *out,size_t capacity){
 if(!out||capacity<32)return ESP_ERR_INVALID_ARG;
 if(!s_connected)return snprintf(out,capacity,"{\"wifi\":\"disconnected\"}")<(int)capacity?ESP_OK:ESP_ERR_INVALID_SIZE;
 esp_netif_ip_info_t ip={0};esp_netif_get_ip_info(s_netif,&ip);
 return snprintf(out,capacity,"{\"wifi\":\"connected\",\"ip\":\"%d.%d.%d.%d\"}",IP2STR(&ip.ip))<(int)capacity?ESP_OK:ESP_ERR_INVALID_SIZE;
}
