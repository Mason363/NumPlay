/* The calculator: keys, time, the screen and files (EADK, and NumPlay's careful file helpers). */
#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#define NP_SAVES_IMPL
#include "../../common/np_saves.h"
#include "plat.h"

#ifndef NP_PORT /* (another target: platform/port.mk names the app) */
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "Friday Night Funkin'";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif

#define KEY(k) ((uint64_t)1 << (k))

uint32_t plat_keys(void) {
  uint64_t k = eadk_keyboard_scan();
  uint32_t r = 0;
  if (k & KEY(eadk_key_left)) r |= FK_LEFT;
  if (k & KEY(eadk_key_down)) r |= FK_DOWN;
  if (k & KEY(eadk_key_up)) r |= FK_UP;
  if (k & KEY(eadk_key_right)) r |= FK_RIGHT;
  if (k & KEY(eadk_key_seven)) r |= FK_7;
  if (k & KEY(eadk_key_eight)) r |= FK_8;
  if (k & KEY(eadk_key_left_parenthesis)) r |= FK_LPAR;
  if (k & KEY(eadk_key_right_parenthesis)) r |= FK_RPAR;
  if (k & (KEY(eadk_key_ok) | KEY(eadk_key_exe))) r |= FK_OK;
  if (k & (KEY(eadk_key_back) | KEY(eadk_key_backspace))) r |= FK_BACK;
  if (k & KEY(eadk_key_home)) r |= FK_HOME;
  if (k & KEY(eadk_key_shift)) r |= FK_SHIFT;
  return r;
}
uint32_t plat_millis(void) { return (uint32_t)eadk_timing_millis(); }
void plat_sleep(uint32_t ms) { eadk_timing_msleep(ms); }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  eadk_display_push_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, (const eadk_color_t *)px);
}
bool plat_save(const char *name, const void *data, uint32_t len) { return ef_write(name, data, len); }
const uint8_t *plat_load(const char *name, uint32_t *len) { return ef_read(name, len); }
void plat_begin(void) { np_app_begin(); }
int plat_end(void) { return np_app_end(); }
