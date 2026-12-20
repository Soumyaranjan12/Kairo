#include "kairo_runtime.h"

#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

#include "esp_log.h"
#include "esp_spiffs.h"
#include "wasm_export.h"

#define KAIRO_WASM_FILE_LIMIT (512U * 1024U)
#define KAIRO_WASM_STACK_SIZE (16U * 1024U)
#define KAIRO_WASM_HEAP_SIZE (64U * 1024U)

static const char *TAG = "kairo_wasm";
static bool s_wamr_ready;
static bool s_apps_mounted;

static bool valid_app_id(const char *id)
{
    if (!id || !id[0] || strlen(id) > 32) return false;
    for (const char *p = id; *p; ++p) {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '_' || *p == '-')) return false;
    }
    return true;
}

esp_err_t kairo_runtime_init(void)
{
    if (!s_wamr_ready) {
        if (!wasm_runtime_init()) {
            ESP_LOGE(TAG, "WAMR initialization failed");
            return ESP_FAIL;
        }
        s_wamr_ready = true;
        ESP_LOGI(TAG, "WAMR initialized (ESP32-S3 interpreter; bounded app stack/heap)");
    }

    const esp_vfs_spiffs_conf_t conf = {
        .base_path = "/apps",
        .partition_label = "spiffs",
        .max_files = 6,
        .format_if_mount_failed = false,
    };
    esp_err_t err = esp_vfs_spiffs_register(&conf);
    if (err == ESP_OK) {
        s_apps_mounted = true;
        size_t total = 0, used = 0;
        if (esp_spiffs_info("spiffs", &total, &used) == ESP_OK) {
            ESP_LOGI(TAG, "WASM app volume mounted: %u/%u bytes used", used, total);
        }
        return ESP_OK;
    }

    // Firmware must remain usable when the optional app volume is blank or absent.
    ESP_LOGW(TAG, "App volume unavailable (%s); firmware continues without installed apps",
             esp_err_to_name(err));
    return ESP_OK;
}

esp_err_t kairo_runtime_run_app(const char *app_id)
{
    if (!s_wamr_ready) return ESP_ERR_INVALID_STATE;
    if (!valid_app_id(app_id)) return ESP_ERR_INVALID_ARG;
    if (!s_apps_mounted) return ESP_ERR_NOT_FOUND;

    char path[64];
    int path_len = snprintf(path, sizeof(path), "/apps/%.32s/main.wasm", app_id);
    if (path_len <= 0 || (size_t)path_len >= sizeof(path)) return ESP_ERR_INVALID_ARG;

    FILE *file = fopen(path, "rb");
    if (!file) return ESP_ERR_NOT_FOUND;
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return ESP_FAIL;
    }
    long file_size = ftell(file);
    if (file_size <= 0 || (unsigned long)file_size > KAIRO_WASM_FILE_LIMIT) {
        fclose(file);
        return ESP_ERR_INVALID_SIZE;
    }
    rewind(file);

    uint8_t *wasm = malloc((size_t)file_size);
    if (!wasm) {
        fclose(file);
        return ESP_ERR_NO_MEM;
    }
    size_t bytes_read = fread(wasm, 1, (size_t)file_size, file);
    fclose(file);
    if (bytes_read != (size_t)file_size) {
        free(wasm);
        return ESP_FAIL;
    }

    char error[160] = {0};
    wasm_module_t module = wasm_runtime_load(wasm, (uint32_t)bytes_read,
                                              error, sizeof(error));
    free(wasm);
    if (!module) {
        ESP_LOGE(TAG, "WASM load failed for %s: %s", app_id, error);
        return ESP_ERR_INVALID_ARG;
    }

    wasm_module_inst_t instance = wasm_runtime_instantiate(
        module, KAIRO_WASM_STACK_SIZE, KAIRO_WASM_HEAP_SIZE,
        error, sizeof(error));
    if (!instance) {
        ESP_LOGE(TAG, "WASM instantiate failed for %s: %s", app_id, error);
        wasm_runtime_unload(module);
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "Launching WASM app: %s", app_id);
    wasm_application_execute_main(instance, 0, NULL);
    const char *exception = wasm_runtime_get_exception(instance);
    const bool trapped = (exception != NULL);
    if (trapped) {
        ESP_LOGE(TAG, "WASM app %s trapped: %s", app_id, exception);
    }

    wasm_runtime_deinstantiate(instance);
    wasm_runtime_unload(module);
    return trapped ? ESP_FAIL : ESP_OK;
}

esp_err_t kairo_runtime_list_apps(char *out, size_t capacity)
{
    if (!out || capacity < 16) return ESP_ERR_INVALID_ARG;
    if (!s_apps_mounted) {
        int n = snprintf(out, capacity, "{\"apps\":[]}");
        return (n > 0 && (size_t)n < capacity) ? ESP_OK : ESP_ERR_INVALID_SIZE;
    }

    DIR *dir = opendir("/apps");
    if (!dir) return ESP_ERR_NOT_FOUND;
    size_t used = (size_t)snprintf(out, capacity, "{\"apps\":[");
    bool first = true;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (!valid_app_id(entry->d_name)) continue;
        char app_path[64];
        snprintf(app_path, sizeof(app_path), "/apps/%.32s", entry->d_name);
        struct stat st;
        if (stat(app_path, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        char wasm_path[80];
        snprintf(wasm_path, sizeof(wasm_path), "%s/main.wasm", app_path);
        if (stat(wasm_path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        int n = snprintf(out + used, capacity - used, "%s\"%s\"",
                         first ? "" : ",", entry->d_name);
        if (n < 0 || (size_t)n >= capacity - used) {
            closedir(dir);
            return ESP_ERR_INVALID_SIZE;
        }
        used += (size_t)n;
        first = false;
    }
    closedir(dir);
    if (used + 3 > capacity) return ESP_ERR_INVALID_SIZE;
    memcpy(out + used, "]}", 3);
    return ESP_OK;
}
