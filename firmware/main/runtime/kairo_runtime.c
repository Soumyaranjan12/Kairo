#include "kairo_runtime.h"
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <dirent.h>
#include <sys/stat.h>
#include "esp_log.h"
#include "esp_spiffs.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "drivers/kairo_accel.h"
#include "drivers/kairo_audio.h"
#include "drivers/kairo_display.h"
#include "network/kairo_network.h"
#define LUA_MEMORY_LIMIT (256U*1024U)
#define LUA_SCRIPT_LIMIT (32U*1024U)
#define LUA_INSTRUCTION_BUDGET 200000
static const char *TAG="kairo_lua";
static size_t s_memory_used;
static int s_budget;
static void *limited_alloc(void *ud,void *ptr,size_t old_size,size_t new_size){
 size_t *used=(size_t *)ud;size_t old=ptr?old_size:0;
 if(new_size==0){free(ptr);*used=(*used>=old)?*used-old:0;return NULL;}
 if(new_size>old&&(*used+(new_size-old)>LUA_MEMORY_LIMIT))return NULL;
 void *next=realloc(ptr,new_size);if(next)*used=(*used>=old?*used-old:0)+new_size;return next;
}
static int l_kairo_log(lua_State *L){const char *msg=luaL_checkstring(L,1);ESP_LOGI(TAG,"app: %s",msg);return 0;}
static void budget_hook(lua_State *L,lua_Debug *ar){(void)ar;s_budget-=1000;if(s_budget<=0)luaL_error(L,"execution budget exceeded");}
static int l_kairo_accel(lua_State *L){
 int16_t x=0,y=0,z=0;esp_err_t e=kairo_accel_read(&x,&y,&z);
 if(e!=ESP_OK)return luaL_error(L,"accelerometer unavailable: %s",esp_err_to_name(e));
 lua_pushinteger(L,x);lua_pushinteger(L,y);lua_pushinteger(L,z);return 3;
}
static int l_kairo_tone(lua_State *L){
 lua_Integer hz=luaL_checkinteger(L,1),ms=luaL_checkinteger(L,2);
 if(hz<100||hz>4000||ms<1||ms>1000)return luaL_error(L,"tone range: 100-4000 Hz, 1-1000 ms");
 lua_pushboolean(L,kairo_audio_play_tone((uint16_t)hz,(uint16_t)ms)==ESP_OK);return 1;
}
static int l_kairo_notify(lua_State *L){
 const char *title=luaL_checkstring(L,1);const char *body=luaL_optstring(L,2,"");
 lua_pushboolean(L,kairo_display_show_notification("Kairo App",title,body)==ESP_OK);return 1;
}
static int l_kairo_status(lua_State *L){
 const char *status=luaL_checkstring(L,1);
 lua_pushboolean(L,kairo_display_set_status(status)==ESP_OK);return 1;
}
static int l_kairo_network_status(lua_State *L){
 char status[128]={0};esp_err_t e=kairo_network_status_json(status,sizeof(status));
 if(e!=ESP_OK)return luaL_error(L,"network status unavailable");
 lua_pushstring(L,status);return 1;
}
static void open_sandbox(lua_State *L){
 luaL_requiref(L,LUA_GNAME,luaopen_base,1);lua_pop(L,1);
 luaL_requiref(L,LUA_TABLIBNAME,luaopen_table,1);lua_pop(L,1);
 luaL_requiref(L,LUA_STRLIBNAME,luaopen_string,1);lua_pop(L,1);
 luaL_requiref(L,LUA_MATHLIBNAME,luaopen_math,1);lua_pop(L,1);
 luaL_requiref(L,LUA_UTF8LIBNAME,luaopen_utf8,1);lua_pop(L,1);
 lua_pushnil(L);lua_setglobal(L,"dofile");lua_pushnil(L);lua_setglobal(L,"loadfile");
 lua_pushnil(L);lua_setglobal(L,"load");lua_pushnil(L);lua_setglobal(L,"collectgarbage");
 lua_newtable(L);
 lua_pushcfunction(L,l_kairo_log);lua_setfield(L,-2,"log");
 lua_pushcfunction(L,l_kairo_accel);lua_setfield(L,-2,"read_accel");
 lua_pushcfunction(L,l_kairo_tone);lua_setfield(L,-2,"play_tone");
 lua_pushcfunction(L,l_kairo_notify);lua_setfield(L,-2,"notify");
 lua_pushcfunction(L,l_kairo_status);lua_setfield(L,-2,"set_status");
 lua_pushcfunction(L,l_kairo_network_status);lua_setfield(L,-2,"network_status");
 lua_setglobal(L,"kairo");
}
esp_err_t kairo_runtime_run(const char *script,size_t length){
 if(!script||!length||length>LUA_SCRIPT_LIMIT)return ESP_ERR_INVALID_SIZE;
 s_memory_used=0;lua_State *L=lua_newstate(limited_alloc,&s_memory_used,0x4B414952U);if(!L)return ESP_ERR_NO_MEM;
 open_sandbox(L);s_budget=LUA_INSTRUCTION_BUDGET;lua_sethook(L,budget_hook,LUA_MASKCOUNT,1000);
 int rc=luaL_loadbufferx(L,script,length,"kairo-app","t");if(rc==LUA_OK)rc=lua_pcall(L,0,0,0);
 if(rc!=LUA_OK){const char *err=lua_tostring(L,-1);ESP_LOGE(TAG,"script failed: %s",err?err:"unknown Lua error");}
 lua_close(L);return rc==LUA_OK?ESP_OK:ESP_FAIL;
}
esp_err_t kairo_runtime_run_app(const char *app_id){
 if(!app_id||!app_id[0]||strlen(app_id)>32)return ESP_ERR_INVALID_ARG;
 for(const char *p=app_id;*p;p++)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-'))return ESP_ERR_INVALID_ARG;
 char path[64];snprintf(path,sizeof(path),"/apps/%.32s/main.lua",app_id);
 FILE *f=fopen(path,"rb");if(!f)return ESP_ERR_NOT_FOUND;
 if(fseek(f,0,SEEK_END)!=0){fclose(f);return ESP_FAIL;}
 long size=ftell(f);if(size<=0||size>LUA_SCRIPT_LIMIT){fclose(f);return ESP_ERR_INVALID_SIZE;}
 rewind(f);char *src=malloc((size_t)size);if(!src){fclose(f);return ESP_ERR_NO_MEM;}
 size_t got=fread(src,1,(size_t)size,f);fclose(f);
 esp_err_t e=got==(size_t)size?kairo_runtime_run(src,got):ESP_FAIL;free(src);return e;
}
esp_err_t kairo_runtime_init(void){
 static const char smoke[]="kairo.log('sandboxed Lua runtime ready')";
 ESP_LOGI(TAG,"Lua sandbox: memory=%u bytes script=%u bytes budget=%u instructions",LUA_MEMORY_LIMIT,LUA_SCRIPT_LIMIT,LUA_INSTRUCTION_BUDGET);
 esp_vfs_spiffs_conf_t conf={.base_path="/apps",.partition_label="spiffs",.max_files=4,.format_if_mount_failed=false};
 esp_err_t e=esp_vfs_spiffs_register(&conf);
 if(e!=ESP_OK){ESP_LOGW(TAG,"SPIFFS app volume unavailable (%s); running embedded smoke test",esp_err_to_name(e));return kairo_runtime_run(smoke,sizeof(smoke)-1);}
 size_t total=0,used=0;if(esp_spiffs_info("spiffs",&total,&used)==ESP_OK)ESP_LOGI(TAG,"App storage: %u/%u bytes used",used,total);
 e=kairo_runtime_run_app("hello");
 if(e==ESP_ERR_NOT_FOUND){ESP_LOGW(TAG,"No installed hello app; running embedded smoke test");return kairo_runtime_run(smoke,sizeof(smoke)-1);}
 return e;
}

static bool valid_app_id(const char *id){
 if(!id||!id[0]||strlen(id)>32)return false;
 for(const char *p=id;*p;p++)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-'))return false;
 return true;
}
esp_err_t kairo_runtime_list_apps(char *out,size_t capacity){
 if(!out||capacity<16)return ESP_ERR_INVALID_ARG;
 DIR *dir=opendir("/apps");if(!dir)return ESP_ERR_NOT_FOUND;
 size_t used=(size_t)snprintf(out,capacity,"{\"apps\":[");bool first=true;struct dirent *entry;
 while((entry=readdir(dir))!=NULL){
  if(!valid_app_id(entry->d_name))continue;
  char path[64];snprintf(path,sizeof(path),"/apps/%.32s",entry->d_name);
  struct stat st;if(stat(path,&st)!=0||!S_ISDIR(st.st_mode))continue;
  int n=snprintf(out+used,capacity-used,"%s\"%s\"",first?"":",",entry->d_name);
  if(n<0||(size_t)n>=capacity-used){closedir(dir);return ESP_ERR_INVALID_SIZE;}
  used+=(size_t)n;first=false;
 }
 closedir(dir);
 if(used+3>capacity)return ESP_ERR_INVALID_SIZE;
 memcpy(out+used,"]}",3);return ESP_OK;
}
