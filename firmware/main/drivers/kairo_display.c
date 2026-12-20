#include "kairo_display.h"
#include <stdint.h>
#include <stdio.h>
#include <time.h>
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
#include "kairo_pet.h"
#define LCD_W 240
#define LCD_H 296
#define UI_W 240
#define UI_H 296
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
static lv_obj_t *s_clock_label, *s_date_label, *s_battery_label, *s_face_label, *s_motion_dot;
static uint8_t s_face_index;
static uint32_t s_animation_tick;
typedef struct { uint32_t background, foreground, accent; const char *name; } watchface_theme_t;
static const watchface_theme_t s_faces[10] = {
 {0x080B16,0xF8FAFC,0x38BDF8,"NEBULA"},
 {0x100A0A,0xFFF1F2,0xFB7185,"EMBER"},
 {0x07130F,0xECFDF5,0x34D399,"MATRIX"},
 {0x111019,0xF5F3FF,0xA78BFA,"ORBIT"},
 {0x151108,0xFFFBEB,0xFBBF24,"SOLAR"},
 {0x07121A,0xE0F2FE,0x22D3EE,"TIDAL"},
 {0x160D18,0xFCE7F3,0xF472B6,"PULSE"},
 {0x111111,0xFFFFFF,0xA3E635,"MONO"},
 {0x0D1020,0xE0E7FF,0x818CF8,"AURORA"},
 {0x17100B,0xFEF3C7,0xFB923C,"VINTAGE"}
};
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
static void apply_watchface_theme(void) {
 const watchface_theme_t *f=&s_faces[s_face_index%10];
 lv_obj_t *scr=lv_screen_active();
 lv_obj_set_style_bg_color(scr,lv_color_hex(f->background),0);
 lv_obj_set_style_bg_opa(scr,LV_OPA_COVER,0);
 if(s_clock_label)lv_obj_set_style_text_color(s_clock_label,lv_color_hex(f->foreground),0);
 if(s_date_label)lv_obj_set_style_text_color(s_date_label,lv_color_hex(f->foreground),0);
 if(s_battery_label)lv_obj_set_style_text_color(s_battery_label,lv_color_hex(f->accent),0);
 static const lv_coord_t clock_x[10]={12,12,12,12,12,12,12,12,12,12};
 static const lv_coord_t clock_y[10]={58,52,64,56,70,58,62,56,54,66};
 static const lv_coord_t date_y[10]={110,110,116,108,120,112,112,108,108,116};
 lv_obj_set_pos(s_clock_label,clock_x[s_face_index],clock_y[s_face_index]);
 lv_obj_set_pos(s_date_label,12,date_y[s_face_index]);
 lv_obj_set_pos(s_battery_label,12,152);
 if(s_face_label){lv_label_set_text_fmt(s_face_label,"%02u / 10   %s",s_face_index+1,f->name);lv_obj_set_style_text_color(s_face_label,lv_color_hex(f->accent),0);}
 if(s_motion_dot)lv_obj_set_style_bg_color(s_motion_dot,lv_color_hex(f->accent),0);
}
static void watchface_click_cb(lv_event_t *event) {
 (void)event;s_face_index=(uint8_t)((s_face_index+1U)%10U);apply_watchface_theme();
}
static void watchface_timer_cb(lv_timer_t *timer) {
 (void)timer;
 if(!s_clock_label)return;
 time_t now=time(NULL);struct tm tm_now;
 if(now>1704067200 && localtime_r(&now,&tm_now)) {
  char clock_text[16],date_text[32];
  const char *clock_format=(s_face_index%3U)==0U?"%H:%M:%S":((s_face_index%3U)==1U?"%I:%M %p":"%H:%M");
  strftime(clock_text,sizeof(clock_text),clock_format,&tm_now);
  strftime(date_text,sizeof(date_text),"%a, %d %b %Y",&tm_now);
  lv_label_set_text(s_clock_label,clock_text);lv_label_set_text(s_date_label,date_text);
 } else {
  lv_label_set_text(s_clock_label,"--:--:--");lv_label_set_text(s_date_label,"SYNC TIME FROM PORTAL");
 }
 s_animation_tick++;
 if(s_motion_dot){
  int phase=(int)(s_animation_tick%240U);
  int x=12+(phase*206/240),y=248;
  switch(s_face_index%5U){
   case 1:x=118;y=78+(phase%100);break;
   case 2:x=12+(phase*206/240);y=58+(phase*120/240);break;
   case 3:x=20+((phase/24)%2)*200;y=248;break;
   case 4:x=58+(phase<120?phase:240-phase);y=248;break;
   default:break;
  }
  lv_obj_set_pos(s_motion_dot,x,y);
  if((s_animation_tick%8U)==0U) {
   const watchface_theme_t *f=&s_faces[s_face_index%10];
   lv_obj_set_style_bg_color(s_motion_dot,lv_color_hex((s_animation_tick%16U)?f->accent:f->foreground),0);
  }
 }
}
static void create_home(void){
 lv_obj_t *scr=lv_screen_active();
 lv_obj_clean(scr);
 lv_obj_add_flag(scr,LV_OBJ_FLAG_CLICKABLE);
 lv_obj_set_style_pad_all(scr,0,0);
 lv_obj_t *top=lv_obj_create(scr);lv_obj_remove_style_all(top);
 lv_obj_set_size(top,UI_W,4);lv_obj_set_pos(top,0,0);
 lv_obj_set_style_bg_color(top,lv_color_hex(0xE11D48),0);lv_obj_set_style_bg_opa(top,LV_OPA_COVER,0);
 lv_obj_t *brand=lv_label_create(scr);lv_label_set_text(brand,"KAIRO");
 lv_obj_set_pos(brand,12,12);lv_obj_set_style_text_color(brand,lv_color_hex(0xA1A1AA),0);
 s_face_label=lv_label_create(scr);lv_obj_set_pos(s_face_label,UI_W-112,14);
 s_clock_label=lv_label_create(scr);lv_label_set_text(s_clock_label,"--:--:--");
 lv_obj_set_pos(s_clock_label,12,58);
 s_date_label=lv_label_create(scr);lv_label_set_text(s_date_label,"SYNC TIME FROM PORTAL");
 lv_obj_set_pos(s_date_label,12,110);
 s_battery_label=lv_label_create(scr);lv_label_set_text(s_battery_label,"BATTERY --% (UNKNOWN)");
 lv_obj_set_pos(s_battery_label,12,152);
 s_motion_dot=lv_obj_create(scr);lv_obj_remove_style_all(s_motion_dot);
 lv_obj_set_size(s_motion_dot,10,10);lv_obj_set_style_radius(s_motion_dot,5,0);
 lv_obj_set_style_bg_opa(s_motion_dot,LV_OPA_COVER,0);lv_obj_set_pos(s_motion_dot,12,248);
 lv_obj_t *hint=lv_label_create(scr);lv_label_set_text(hint,"TAP OR VOL +/- TO CHANGE FACE");
 lv_obj_set_pos(hint,12,UI_H-24);lv_obj_set_style_text_color(hint,lv_color_hex(0x71717A),0);
 lv_obj_add_event_cb(scr,watchface_click_cb,LV_EVENT_CLICKED,NULL);
 kairo_pet_create(scr);
 apply_watchface_theme();
 lv_timer_create(watchface_timer_cb,250,NULL);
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
 esp_lcd_panel_io_spi_config_t io=JD9853_PANEL_IO_SPI_CONFIG(PIN_LCD_CS,PIN_LCD_DC,NULL,NULL);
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
 ESP_LOGI(TAG,"JD9853 240x296 portrait UI ready; SPI2 SCLK=%d MOSI=%d CS=%d DC=%d RST=%d BL=%d; rotation swap_xy=0 mirror_x=0 mirror_y=0",PIN_LCD_SCLK,PIN_LCD_MOSI,PIN_LCD_CS,PIN_LCD_DC,PIN_LCD_RST,PIN_LCD_BL);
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
esp_err_t kairo_display_next_watchface(int direction){
 if(!s_disp)return ESP_ERR_INVALID_STATE;
 if(!lvgl_port_lock(0))return ESP_ERR_TIMEOUT;
 if(direction<0)s_face_index=(uint8_t)((s_face_index+9U)%10U);
 else s_face_index=(uint8_t)((s_face_index+1U)%10U);
 apply_watchface_theme();lvgl_port_unlock();return ESP_OK;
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
 lv_obj_set_pos(s_cal_label,42,UI_H-28);lvgl_port_unlock();return ESP_OK;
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
  s_notification_card=lv_obj_create(lv_screen_active());lv_obj_set_size(s_notification_card,220,92);lv_obj_set_pos(s_notification_card,10,176);
  lv_obj_set_style_bg_color(s_notification_card,lv_color_hex(0x241018),0);lv_obj_set_style_bg_opa(s_notification_card,LV_OPA_COVER,0);
  lv_obj_set_style_border_color(s_notification_card,lv_color_hex(0xE11D48),0);lv_obj_set_style_radius(s_notification_card,10,0);
  s_notification_title=lv_label_create(s_notification_card);lv_obj_set_pos(s_notification_title,8,8);
  s_notification_body=lv_label_create(s_notification_card);lv_obj_set_pos(s_notification_body,8,34);
  lv_obj_set_width(s_notification_body,196);
 }
 char heading[96];snprintf(heading,sizeof(heading),"%s  •  %s",app&&app[0]?app:"NOTIFICATION",title&&title[0]?title:"New alert");
 lv_label_set_text(s_notification_title,heading);
 lv_label_set_text(s_notification_body,message&&message[0]?message:"");
 lvgl_port_unlock();return ESP_OK;
}
