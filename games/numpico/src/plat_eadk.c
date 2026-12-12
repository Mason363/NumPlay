/* The calculator: keys, time, the screen, files and RAM (EADK, and NumPlay's careful file helpers). */
#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#include "gfx.h"
#include "plat.h"

#ifndef NP_PORT /* (another target: platform/port.mk names the app) */
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "NumPico";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif

#define KEY(k) ((uint64_t)1 << (k))

uint32_t plat_keys(void) {
  uint64_t k = eadk_keyboard_scan();
  uint32_t r = 0;
  if (k & (KEY(eadk_key_left) | KEY(eadk_key_four))) r |= PK_LEFT;
  if (k & (KEY(eadk_key_right) | KEY(eadk_key_six))) r |= PK_RIGHT;
  if (k & (KEY(eadk_key_up) | KEY(eadk_key_eight))) r |= PK_UP;
  if (k & (KEY(eadk_key_down) | KEY(eadk_key_two))) r |= PK_DOWN;
  if (k & (KEY(eadk_key_ok) | KEY(eadk_key_exe))) r |= PK_O | PK_OK;
  if (k & (KEY(eadk_key_back) | KEY(eadk_key_ans))) r |= PK_X;
  if (k & KEY(eadk_key_back)) r |= PK_BACK;
  if (k & KEY(eadk_key_backspace)) r |= PK_MENU;
  if (k & KEY(eadk_key_home)) r |= PK_HOME;
  return r;
}
uint32_t plat_millis(void) { return (uint32_t)eadk_timing_millis(); }
void plat_sleep(uint32_t ms) { eadk_timing_msleep(ms); }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  eadk_display_push_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, (const eadk_color_t *)px);
}
void np_push(int x, int y, int w, int h, const color_t *px) { plat_push(x, y, w, h, px); }
bool plat_save(const char *name, const void *data, uint32_t len) { return ef_write(name, data, len); }
const uint8_t *plat_load(const char *name, uint32_t *len) { return ef_read(name, len); }
uint32_t plat_random(void) { return eadk_random(); }
#ifdef NP_PORT /* (Lua gets PICO-8's own 2 MB, where the target has them) */
#include <stdlib.h>
#define LUA_RAM (2u << 20)
static uint8_t *lua_ram;
#endif
void plat_heap(uint8_t **start, uint8_t **end) {
#ifdef NP_PORT
  if (!lua_ram) lua_ram = malloc(LUA_RAM);
  if (lua_ram) {
    *start = lua_ram, *end = lua_ram + LUA_RAM;
    return;
  }
#endif
  extern char _heap_start[], _heap_end[];
  *start = (uint8_t *)_heap_start, *end = (uint8_t *)_heap_end;
}
#ifndef NP_PORT /* (another target's malloc is its own) */
/* nothing takes memory with malloc (Lua has the RAM after the app's: heap.c), but newlib's printf names it */
void *_sbrk(ptrdiff_t incr) {
  (void)incr;
  return (void *)-1;
}
#endif
void plat_begin(void) { np_app_begin(); }
int plat_end(void) {
#ifdef NP_PORT
  free(lua_ram);
  lua_ram = NULL;
#endif
  return np_app_end();
}
