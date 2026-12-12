/* NumWorks calculator platform layer (EADK + Epsilon safe exit and file helpers). */
#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#define NP_SAVES_IMPL
#include "../../common/np_saves.h"
#include "plat.h"

#ifndef NP_PORT
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "Ragdoll Archers";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif

#define KEY(k) ((uint64_t)1 << (k))

uint32_t plat_keys(void) {
  uint64_t k = eadk_keyboard_scan();
  uint32_t r = 0;
  if (k & (KEY(eadk_key_ok) | KEY(eadk_key_exe))) r |= KB_OK;
  if (k & KEY(eadk_key_up)) r |= KB_UP;
  if (k & KEY(eadk_key_down)) r |= KB_DOWN;
  if (k & KEY(eadk_key_left)) r |= KB_LEFT;
  if (k & KEY(eadk_key_right)) r |= KB_RIGHT;
  if (k & (KEY(eadk_key_back) | KEY(eadk_key_backspace))) r |= KB_BACK;
  if (k & (KEY(eadk_key_home) | KEY(eadk_key_on_off))) r |= KB_HOME;
  if (k & (KEY(eadk_key_shift) | KEY(eadk_key_alpha) | KEY(eadk_key_zero))) r |= KB_JUMP;
  if (k & KEY(eadk_key_one)) r |= KB_SLOT1;
  if (k & KEY(eadk_key_two)) r |= KB_SLOT2;
  if (k & KEY(eadk_key_three)) r |= KB_SLOT3;
  if (k & (KEY(eadk_key_toolbox) | KEY(eadk_key_var))) r |= KB_CYCLE;
  /* 2P shared keypad: P1 uses left keys (xnt/ln/alpha/shift), P2 uses D-pad/OK/EXE */
  if (k & KEY(eadk_key_xnt)) r |= KB_P2_UP;
  if (k & KEY(eadk_key_ln)) r |= KB_P2_DOWN;
  if (k & (KEY(eadk_key_square) | KEY(eadk_key_alpha))) r |= KB_P2_FIRE;
  if (k & KEY(eadk_key_shift)) r |= KB_P2_JUMP;
  if (k & KEY(eadk_key_zero)) r |= KB_ZERO;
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
