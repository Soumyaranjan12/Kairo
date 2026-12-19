#include "kairo_ota.h"
#include <string.h>
#include "esp_log.h"
#include "esp_err.h"
#if defined(CONFIG_SECURE_BOOT) && CONFIG_SECURE_BOOT
#include "esp_secure_boot.h"
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"
#include "esp_system.h"
#endif
#define RELEASE_URL_PREFIX "https://github.com/Soumyaranjan12/Kairo/releases/download/"
static const char *TAG="kairo_ota";
esp_err_t kairo_ota_install_release(const char *url) {
 if(!url||strncmp(url,RELEASE_URL_PREFIX,sizeof(RELEASE_URL_PREFIX)-1)!=0)return ESP_ERR_INVALID_ARG;
#if defined(CONFIG_SECURE_BOOT) && CONFIG_SECURE_BOOT
 if(!esp_secure_boot_enabled()){ESP_LOGE(TAG,"Secure Boot is not active; refusing OTA");return ESP_ERR_INVALID_STATE;}
 esp_http_client_config_t http={.url=url,.timeout_ms=15000,.crt_bundle_attach=esp_crt_bundle_attach,.keep_alive_enable=true};
 esp_https_ota_config_t cfg={.http_config=&http};
 ESP_LOGW(TAG,"Starting signed HTTPS OTA from approved Kairo release host");
 esp_err_t e=esp_https_ota(&cfg);
 if(e==ESP_OK){ESP_LOGI(TAG,"OTA image accepted; rebooting into candidate image");esp_restart();}
 return e;
#else
 ESP_LOGE(TAG,"OTA disabled: build and provision Secure Boot V2 before enabling release installation");
 return ESP_ERR_NOT_SUPPORTED;
#endif
}
