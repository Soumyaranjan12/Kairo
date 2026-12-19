#include "kairo_display.h"
#include <stdint.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "esp_lcd_jd9853.h"
#define LCD_W 240
#define LCD_H 296
#define PIN_LCD_DC 8
#define PIN_LCD_SCLK 9
#define PIN_LCD_MOSI 10
#define PIN_LCD_CS 14
#define PIN_LCD_RST 17
#define PIN_LCD_BL 13
#define LCD_HOST SPI2_HOST
static const char *TAG="kairo_display";
static esp_lcd_panel_io_handle_t s_io;
static esp_lcd_panel_handle_t s_panel;
static const jd9853_lcd_init_cmd_t s_init[] = {
 {0xDF,(uint8_t[]){0x98,0x53},2,0},{0xDE,(uint8_t[]){0x00},1,0},{0xB2,(uint8_t[]){0x25},1,0},
 {0xB7,(uint8_t[]){0x00,0x29,0x00,0x51},4,0},{0xBB,(uint8_t[]){0x4F,0x1A,0x55,0x73,0x63,0xF0},6,0},
 {0xC0,(uint8_t[]){0x44,0xA4},2,0},{0xC1,(uint8_t[]){0x12},1,0},
 {0xC3,(uint8_t[]){0x7D,0x07,0x14,0x06,0xC8,0x71,0x6C,0x77},8,0},
 {0xC4,(uint8_t[]){0x00,0x00,0x94,0x79,0x25,0x0A,0x16,0x79,0x25,0x0A,0x16,0x82},12,0},
 {0xC8,(uint8_t[]){0x3F,0x34,0x2D,0x26,0x2B,0x2B,0x25,0x24,0x23,0x22,0x20,0x17,0x14,0x0E,0x06,0x00,0x3F,0x34,0x2D,0x26,0x2B,0x2B,0x25,0x24,0x23,0x22,0x20,0x17,0x14,0x0E,0x06,0x00},32,0},
 {0xD0,(uint8_t[]){0x04,0x06,0x6B,0x0F,0x00},5,0},{0xD7,(uint8_t[]){0x00,0x30},2,0},
 {0xE6,(uint8_t[]){0x10},1,0},{0xDE,(uint8_t[]){0x01},1,0},{0xB7,(uint8_t[]){0x03,0x13,0xEF,0x35,0x35},5,0},
 {0xC1,(uint8_t[]){0x14,0x15,0xC0},3,0},{0xC2,(uint8_t[]){0x06,0x3A},2,0},{0xC4,(uint8_t[]){0x72,0x12},2,0},
 {0xBE,(uint8_t[]){0x00},1,0},{0xDE,(uint8_t[]){0x00},1,0},{0x35,(uint8_t[]){0x00},1,0},
 {0x3A,(uint8_t[]){0x05},1,0},{0x2A,(uint8_t[]){0x00,0x00,0x00,0xEF},4,0},
 {0x2B,(uint8_t[]){0x00,0x00,0x01,0x27},4,0},{0x11,NULL,0,120},{0x29,NULL,0,10}
};
static esp_err_t bars(void) {
 static const uint16_t colors[]={0xF800,0xFD20,0xFFE0,0x07E0,0x07FF,0x001F,0xFFFF,0x0000};
 uint16_t line[LCD_W];
 for(int y=0;y<LCD_H;y++){
  for(int x=0;x<LCD_W;x++)line[x]=colors[(x*8)/LCD_W];
  ESP_RETURN_ON_ERROR(esp_lcd_panel_draw_bitmap(s_panel,0,y,LCD_W,y+1,line),TAG,"color bar draw");
 }
 return ESP_OK;
}
esp_err_t kairo_display_init(void) {
 gpio_config_t bl={.pin_bit_mask=1ULL<<PIN_LCD_BL,.mode=GPIO_MODE_OUTPUT};
 ESP_RETURN_ON_ERROR(gpio_config(&bl),TAG,"backlight config");
 ESP_RETURN_ON_ERROR(gpio_set_level(PIN_LCD_BL,0),TAG,"backlight off");
 spi_bus_config_t bus=JD9853_PANEL_BUS_SPI_CONFIG(PIN_LCD_SCLK,PIN_LCD_MOSI,LCD_W*40*2);
 ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_HOST,&bus,SPI_DMA_CH_AUTO),TAG,"SPI bus init");
 esp_lcd_panel_io_spi_config_t io=JD9853_PANEL_IO_SPI_CONFIG(PIN_LCD_CS,PIN_LCD_DC,NULL,NULL);
 io.pclk_hz=40*1000*1000;
 ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST,&io,&s_io),TAG,"panel IO");
 jd9853_vendor_config_t vendor={.init_cmds=s_init,.init_cmds_size=sizeof(s_init)/sizeof(s_init[0])};
 esp_lcd_panel_dev_config_t cfg={.reset_gpio_num=PIN_LCD_RST,.rgb_endian=LCD_RGB_ENDIAN_BGR,.bits_per_pixel=16,.vendor_config=&vendor};
 ESP_RETURN_ON_ERROR(esp_lcd_new_panel_jd9853(s_io,&cfg,&s_panel),TAG,"JD9853 create");
 ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel),TAG,"panel reset");
 ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel),TAG,"panel init");
 ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(s_panel,true),TAG,"display on");
 ESP_RETURN_ON_ERROR(bars(),TAG,"color bars");
 ESP_RETURN_ON_ERROR(gpio_set_level(PIN_LCD_BL,1),TAG,"backlight on");
 ESP_LOGI(TAG,"JD9853 240x296 initialized; RGB565 color bars sent");
 return ESP_OK;
}
