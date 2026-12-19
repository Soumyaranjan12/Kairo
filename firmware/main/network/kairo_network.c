#include "kairo_network.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "kairo_network";
static esp_netif_t *s_netif;
static bool s_initialized;
static bool s_connected;
static unsigned s_retries;

static void event_handler(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_connected = false;
        if (s_retries < 10) {
            s_retries++;
            (void)esp_wifi_connect();
        } else {
            ESP_LOGW(TAG, "Wi-Fi retry limit reached");
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)data;
        s_connected = true;
        s_retries = 0;
        ESP_LOGI(TAG, "Wi-Fi connected; IP=" IPSTR, IP2STR(&event->ip_info.ip));
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        ESP_LOGI(TAG, "Wi-Fi link established");
    }
}

esp_err_t kairo_network_init(void) {
    if (s_initialized) return ESP_OK;

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;

    s_netif = esp_netif_create_default_wifi_sta();
    if (!s_netif) return ESP_FAIL;

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&cfg), TAG, "Wi-Fi init");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "Wi-Fi storage");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "Wi-Fi mode");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler, NULL), TAG, "Wi-Fi events");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, event_handler, NULL), TAG, "IP events");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "Wi-Fi start");
    s_initialized = true;

    char ssid[33] = {0};
    char password[65] = {0};
    nvs_handle_t handle;
    if (nvs_open("kairo", NVS_READONLY, &handle) == ESP_OK) {
        size_t ssid_size = sizeof(ssid);
        size_t password_size = sizeof(password);
        esp_err_t ssid_err = nvs_get_str(handle, "wifi_ssid", ssid, &ssid_size);
        esp_err_t password_err = nvs_get_str(handle, "wifi_pass", password, &password_size);
        nvs_close(handle);

        if (ssid_err == ESP_OK && password_err == ESP_OK && ssid[0]) {
            wifi_config_t wifi_cfg = {0};
            memcpy(wifi_cfg.sta.ssid, ssid, strlen(ssid));
            memcpy(wifi_cfg.sta.password, password, strlen(password));
            ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg), TAG, "restore Wi-Fi credentials");
            ESP_RETURN_ON_ERROR(esp_wifi_connect(), TAG, "connect stored Wi-Fi");
        } else {
            ESP_LOGI(TAG, "No saved Wi-Fi credentials");
        }
    } else {
        ESP_LOGI(TAG, "No saved Wi-Fi credentials");
    }

    return ESP_OK;
}

esp_err_t kairo_network_set_credentials(const char *ssid, const char *password) {
    if (!ssid || !password) return ESP_ERR_INVALID_ARG;

    size_t ssid_len = strlen(ssid);
    size_t password_len = strlen(password);
    if (ssid_len == 0 || ssid_len > 32 || password_len > 64) return ESP_ERR_INVALID_SIZE;

    nvs_handle_t handle;
    ESP_RETURN_ON_ERROR(nvs_open("kairo", NVS_READWRITE, &handle), TAG, "open NVS");
    esp_err_t err = nvs_set_str(handle, "wifi_ssid", ssid);
    if (err == ESP_OK) err = nvs_set_str(handle, "wifi_pass", password);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    if (err != ESP_OK) return err;

    if (!s_initialized) {
        err = kairo_network_init();
        if (err != ESP_OK) return err;
    }

    s_retries = 10;
    (void)esp_wifi_disconnect();
    wifi_config_t wifi_cfg = {0};
    memcpy(wifi_cfg.sta.ssid, ssid, ssid_len);
    memcpy(wifi_cfg.sta.password, password, password_len);
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg), TAG, "set Wi-Fi credentials");
    s_retries = 0;
    return esp_wifi_connect();
}

esp_err_t kairo_network_status_json(char *out, size_t capacity) {
    if (!out || capacity < 32) return ESP_ERR_INVALID_ARG;
    if (!s_connected) {
        int n = snprintf(out, capacity, "{\"wifi\":\"disconnected\"}");
        return n >= 0 && (size_t)n < capacity ? ESP_OK : ESP_ERR_INVALID_SIZE;
    }

    esp_netif_ip_info_t ip = {0};
    ESP_RETURN_ON_ERROR(esp_netif_get_ip_info(s_netif, &ip), TAG, "read IP info");
    int n = snprintf(out, capacity, "{\"wifi\":\"connected\",\"ip\":\"" IPSTR "\"}", IP2STR(&ip.ip));
    return n >= 0 && (size_t)n < capacity ? ESP_OK : ESP_ERR_INVALID_SIZE;
}
