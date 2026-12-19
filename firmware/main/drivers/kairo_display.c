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
#include "esp_lvgl_port.h"
#include "lvgl.h"
#include "kairo_touch.h"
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
static lv_display_t *s_disp;
static lv_obj_t *s_status_label,*s_cal_dot,*s_cal_label,*s_notification_card,*s_notification_title,*s_notification_body;
static lv_indev_t *s_touch_indev;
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
static void create_home(void){
 lv_obj_t *scr=lv_screen_active();
 lv_obj_set_style_bg_color(scr,lv_color_hex(0x09090D),0);
 lv_obj_set_style_bg_opa(scr,LV_OPA_COVER,0);
 lv_obj_t *accent=lv_obj_create(scr);lv_obj_remove_style_all(accent);
 lv_obj_set_size(accent,LCD_W,5);lv_obj_set_pos(accent,0,0);
 lv_obj_set_style_bg_color(accent,lv_color_hex(0xE11D48),0);lv_obj_set_style_bg_opa(accent,LV_OPA_COVER,0);
 lv_obj_t *title=lv_label_create(scr);lv_label_set_text(title,"KAIRO");
 lv_obj_set_pos(title,18,28);lv_obj_set_style_text_color(title,lv_color_hex(0xFFFFFF),0);
 lv_obj_t *subtitle=lv_label_create(scr);lv_label_set_text(subtitle,"CHEEKO GOTCHI  /  V1.2");
 lv_obj_set_pos(subtitle,20,66);lv_obj_set_style_text_color(subtitle,lv_color_hex(0xA1A1AA),0);
 lv_obj_t *card=lv_obj_create(scr);lv_obj_set_size(card,204,92);lv_obj_set_pos(card,18,108);
 lv_obj_set_style_bg_color(card,lv_color_hex(0x17171F),0);lv_obj_set_style_bg_opa(card,LV_OPA_COVER,0);
 lv_obj_set_style_border_color(card,lv_color_hex(0x30303B),0);lv_obj_set_style_radius(card,12,0);
 lv_obj_t *cap=lv_label_create(card);lv_label_set_text(cap,"SYSTEM STATUS");lv_obj_set_pos(cap,12,10);
 lv_obj_set_style_text_color(cap,lv_color_hex(0xE11D48),0);
 s_status_label=lv_label_create(card);lv_label_set_text(s_status_label,"STARTING FIRMWARE");
 lv_obj_set_pos(s_status_label,12,40);lv_obj_set_style_text_color(s_status_label,lv_color_hex(0xF4F4F5),0);
 lv_obj_t *foot=lv_label_create(scr);lv_label_set_text(foot,"HOLD BOOT AT STARTUP  /  TOUCH CALIBRATION");
 lv_obj_set_pos(foot,12,260);lv_obj_set_style_text_color(foot,lv_color_hex(0x71717A),0);
}
static void touch_read_cb(lv_indev_t *indev,lv_indev_data_t *data){
 (void)indev;int x=0,y=0;
 if(kairo_touch_read(&x,&y)){data->state=LV_INDEV_STATE_PRESSED;data->point.x=x;data->point.y=y;}
 else data->state=LV_INDEV_STATE_RELEASED;
}
esp_err_t kairo_display_init(void){
 gpio_config_t bl={.pin_bit_mask=1ULL<<PIN_LCD_BL,.mode=GPIO_MODE_OUTPUT};
 ESP_RETURN_ON_ERROR(gpio_config(&bl),TAG,"backlight config");
 ESP_RETURN_ON_ERROR(gpio_set_level(PIN_LCD_BL,0),TAG,"backlight off");
 spi_bus_config_t bus=JD9853_PANEL_BUS_SPI_CONFIG(PIN_LCD_SCLK,PIN_LCD_MOSI,LCD_W*40*2);
 ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_HOST,&bus,SPI_DMA_CH_AUTO),TAG,"SPI bus init");
 esp_lcd_panel_io_spi_config_t io=JD9853_PANEL_IO_SPI_CONFIG(PIN_LCD_CS,PIN_LCD_DC,NULL,NULL);io.pclk_hz=40*1000*1000;
 ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST,&io,&s_io),TAG,"panel IO");
 jd9853_vendor_config_t vendor={.init_cmds=s_init,.init_cmds_size=sizeof(s_init)/sizeof(s_init[0])};
 esp_lcd_panel_dev_config_t cfg={.reset_gpio_num=PIN_LCD_RST,.rgb_endian=LCD_RGB_ENDIAN_BGR,.bits_per_pixel=16,.vendor_config=&vendor};
 ESP_RETURN_ON_ERROR(esp_lcd_new_panel_jd9853(s_io,&cfg,&s_panel),TAG,"JD9853 create");
 ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel),TAG,"panel reset");
 ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel),TAG,"panel init");
 ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(s_panel,true),TAG,"display on");
 lvgl_port_cfg_t port=ESP_LVGL_PORT_INIT_CONFIG();port.task_priority=4;port.task_stack=6144;
 ESP_RETURN_ON_ERROR(lvgl_port_init(&port),TAG,"LVGL port init");
 lvgl_port_display_cfg_t disp={.io_handle=s_io,.panel_handle=s_panel,.buffer_size=LCD_W*20,
  .double_buffer=false,.hres=LCD_W,.vres=LCD_H,.monochrome=false,
  .rotation={.swap_xy=false,.mirror_x=false,.mirror_y=false},
  .color_format=LV_COLOR_FORMAT_RGB565,.flags={.buff_dma=1,.swap_bytes=1}};
 s_disp=lvgl_port_add_disp(&disp);if(!s_disp)return ESP_FAIL;
 if(lvgl_port_lock(0)){create_home();lvgl_port_unlock();}
 ESP_RETURN_ON_ERROR(gpio_set_level(PIN_LCD_BL,1),TAG,"backlight on");
 ESP_LOGI(TAG,"JD9853 and LVGL UI initialized");
 return ESP_OK;
}
esp_err_t kairo_display_attach_touch(void){
 if(!s_disp)return ESP_ERR_INVALID_STATE;
 if(s_touch_indev)return ESP_OK;
 s_touch_indev=lv_indev_create();if(!s_touch_indev)return ESP_ERR_NO_MEM;
 lv_indev_set_type(s_touch_indev,LV_INDEV_TYPE_POINTER);
 lv_indev_set_read_cb(s_touch_indev,touch_read_cb);
 lv_indev_set_display(s_touch_indev,s_disp);
 return ESP_OK;
}
esp_err_t kairo_display_set_status(const char *status){
 if(!status||!s_status_label)return ESP_ERR_INVALID_STATE;
 if(!lvgl_port_lock(0))return ESP_ERR_TIMEOUT;
 lv_label_set_text(s_status_label,status);lvgl_port_unlock();return ESP_OK;
}
esp_err_t kairo_display_show_touch_target(int x,int y,int step){
 if(!s_disp)return ESP_ERR_INVALID_STATE;
 if(!lvgl_port_lock(0))return ESP_ERR_TIMEOUT;
 if(!s_cal_dot){
  s_cal_dot=lv_obj_create(lv_screen_active());lv_obj_remove_style_all(s_cal_dot);
  lv_obj_set_size(s_cal_dot,22,22);lv_obj_set_style_radius(s_cal_dot,11,0);
  lv_obj_set_style_bg_color(s_cal_dot,lv_color_hex(0xFACC15),0);lv_obj_set_style_bg_opa(s_cal_dot,LV_OPA_COVER,0);
  lv_obj_set_style_border_width(s_cal_dot,3,0);lv_obj_set_style_border_color(s_cal_dot,lv_color_hex(0xE11D48),0);
  s_cal_label=lv_label_create(lv_screen_active());lv_obj_set_style_text_color(s_cal_label,lv_color_hex(0xFFFFFF),0);
 }
 lv_obj_set_pos(s_cal_dot,x-11,y-11);lv_label_set_text_fmt(s_cal_label,"TOUCH TARGET  %d / 3",step);
 lv_obj_set_pos(s_cal_label,42,220);lvgl_port_unlock();return ESP_OK;
}
esp_err_t kairo_display_clear_touch_target(void){
 if(!s_disp||!lvgl_port_lock(0))return ESP_ERR_TIMEOUT;
 if(s_cal_dot){lv_obj_delete(s_cal_dot);s_cal_dot=NULL;}
 if(s_cal_label){lv_obj_delete(s_cal_label);s_cal_label=NULL;}
 lvgl_port_unlock();return ESP_OK;
}

esp_err_t kairo_display_show_notification(const char *app,const char *title,const char *message){
 if(!s_disp)return ESP_ERR_INVALID_STATE;
 if(!lvgl_port_lock(0))return ESP_ERR_TIMEOUT;
 if(!s_notification_card){
  s_notification_card=lv_obj_create(lv_screen_active());lv_obj_set_size(s_notification_card,208,92);lv_obj_set_pos(s_notification_card,16,176);
  lv_obj_set_style_bg_color(s_notification_card,lv_color_hex(0x241018),0);lv_obj_set_style_bg_opa(s_notification_card,LV_OPA_COVER,0);
  lv_obj_set_style_border_color(s_notification_card,lv_color_hex(0xE11D48),0);lv_obj_set_style_radius(s_notification_card,10,0);
  s_notification_title=lv_label_create(s_notification_card);lv_obj_set_pos(s_notification_title,8,8);
  s_notification_body=lv_label_create(s_notification_card);lv_obj_set_pos(s_notification_body,8,34);
  lv_obj_set_width(s_notification_body,184);lv_label_set_long_mode(s_notification_body,LV_LABEL_LONG_MODE_DOT);
 }
 char heading[96];snprintf(heading,sizeof(heading),"%s  •  %s",app&&app[0]?app:"NOTIFICATION",title&&title[0]?title:"New alert");
 lv_label_set_text(s_notification_title,heading);
 lv_label_set_text(s_notification_body,message&&message[0]?message:"");
 lvgl_port_unlock();return ESP_OK;
}
