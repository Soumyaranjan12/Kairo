#include "kairo_runtime.h"
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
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
static int l_kairo_log(lua_State *L){
 const char *msg=luaL_checkstring(L,1);ESP_LOGI(TAG,"app: %s",msg);return 0;
}
static void budget_hook(lua_State *L,lua_Debug *ar){
 (void)ar;s_budget-=1000;if(s_budget<=0)luaL_error(L,"execution budget exceeded");
}
static void open_sandbox(lua_State *L){
 luaL_requiref(L,LUA_GNAME,luaopen_base,1);lua_pop(L,1);
 luaL_requiref(L,LUA_TABLIBNAME,luaopen_table,1);lua_pop(L,1);
 luaL_requiref(L,LUA_STRLIBNAME,luaopen_string,1);lua_pop(L,1);
 luaL_requiref(L,LUA_MATHLIBNAME,luaopen_math,1);lua_pop(L,1);
 luaL_requiref(L,LUA_UTF8LIBNAME,luaopen_utf8,1);lua_pop(L,1);
 lua_pushnil(L);lua_setglobal(L,"dofile");
 lua_pushnil(L);lua_setglobal(L,"loadfile");
 lua_pushnil(L);lua_setglobal(L,"load");
 lua_pushnil(L);lua_setglobal(L,"collectgarbage");
 lua_newtable(L);lua_pushcfunction(L,l_kairo_log);lua_setfield(L,-2,"log");lua_setglobal(L,"kairo");
}
esp_err_t kairo_runtime_run(const char *script,size_t length){
 if(!script||!length||length>LUA_SCRIPT_LIMIT)return ESP_ERR_INVALID_SIZE;
 s_memory_used=0;lua_State *L=lua_newstate(limited_alloc,&s_memory_used);if(!L)return ESP_ERR_NO_MEM;
 open_sandbox(L);s_budget=LUA_INSTRUCTION_BUDGET;lua_sethook(L,budget_hook,LUA_MASKCOUNT,1000);
 int rc=luaL_loadbufferx(L,script,length,"kairo-app","t");
 if(rc==LUA_OK)rc=lua_pcall(L,0,0,0);
 if(rc!=LUA_OK){const char *err=lua_tostring(L,-1);ESP_LOGE(TAG,"script failed: %s",err?err:"unknown Lua error");}
 lua_close(L);ESP_LOGI(TAG,"script finished; allocator high-water is bounded to %u bytes",LUA_MEMORY_LIMIT);
 return rc==LUA_OK?ESP_OK:ESP_FAIL;
}
esp_err_t kairo_runtime_init(void){
 static const char smoke[]="kairo.log('sandboxed Lua runtime ready')";
 ESP_LOGI(TAG,"Lua sandbox: memory=%u bytes script=%u bytes budget=%u instructions",LUA_MEMORY_LIMIT,LUA_SCRIPT_LIMIT,LUA_INSTRUCTION_BUDGET);
 return kairo_runtime_run(smoke,sizeof(smoke)-1);
}
