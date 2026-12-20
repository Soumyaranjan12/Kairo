idf_component_register(
 SRCS "main.c" "board/cheeko_board.c"
      "drivers/kairo_display.c" "drivers/kairo_pet.c" "drivers/kairo_touch.c"
      "drivers/kairo_accel.c" "drivers/kairo_buttons.c" "drivers/kairo_audio.c"
      "drivers/kairo_ble.c" "drivers/kairo_ancs.c" "runtime/kairo_runtime.c" "ota/kairo_ota.c" "network/kairo_network.c"
 INCLUDE_DIRS "." "board" "drivers" "runtime" "ota"
 REQUIRES driver esp_lcd esp_lcd_jd9853 esp_driver_i2s bt nvs_flash wasm-micro-runtime esp_https_ota app_update spiffs esp_lvgl_port lvgl esp_wifi esp_event esp_netif
)
