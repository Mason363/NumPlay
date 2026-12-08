/* The calculator: EADK display, keyboard, time and files. */
#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#include "plat.h"

#define KEY(k) ((uint64_t)1 << (k))

uint32_t plat_keys(void) {
  static const uint8_t digits[10] = {eadk_key_one, eadk_key_two, eadk_key_three, eadk_key_four, eadk_key_five,
                                     eadk_key_six, eadk_key_seven, eadk_key_eight, eadk_key_nine, eadk_key_zero};
  uint64_t k = eadk_keyboard_scan();
  uint32_t r = 0;
  if (k & KEY(eadk_key_left)) r |= K_LEFT;
  if (k & KEY(eadk_key_right)) r |= K_RIGHT;
  if (k & KEY(eadk_key_up)) r |= K_UP;
  if (k & KEY(eadk_key_down)) r |= K_DOWN;
  if (k & KEY(eadk_key_ok)) r |= K_OK;
  if (k & KEY(eadk_key_exe)) r |= K_EXE;
  if (k & KEY(eadk_key_back)) r |= K_BACK;
  if (k & KEY(eadk_key_shift)) r |= K_SHIFT;
  if (k & KEY(eadk_key_home)) r |= K_HOME;
  if (k & KEY(eadk_key_alpha)) r |= K_ALPHA;
  if (k & KEY(eadk_key_multiplication)) r |= K_MUL;
  if (k & KEY(eadk_key_division)) r |= K_DIV;
  if (k & KEY(eadk_key_toolbox)) r |= K_TOOLBOX;
  if (k & KEY(eadk_key_var)) r |= K_VAR;
  if (k & KEY(eadk_key_backspace)) r |= K_DEL;
  if (k & KEY(eadk_key_xnt)) r |= K_XNT;
  for (int i = 0; i < 10; i++)
    if (k & KEY(digits[i])) r |= K_D1 << i;
  if (k) r |= K_ANY;
  return r;
}

uint32_t plat_millis(void) { return (uint32_t)eadk_timing_millis(); }
void plat_sleep(uint32_t ms) { eadk_timing_msleep(ms); }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  eadk_display_push_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, px);
}
bool plat_save(const char *name, const void *data, uint32_t len) { return ef_write(name, data, len); }
const uint8_t *plat_load(const char *name, uint32_t *len) { return ef_read(name, len); }
uint8_t *plat_reserve(const char *name, uint32_t len) {
  uint32_t n;
  return ef_write(name, NULL, len) ? (uint8_t *)(uintptr_t)ef_read(name, &n) : NULL;   /* (the storage is RAM) */
}
void plat_reserved(const char *name, uint32_t len) { (void)name, (void)len; }
bool plat_remove(const char *name) { return ef_remove(name); }
uint32_t plat_random(void) { return eadk_random(); }
void plat_begin(void) { np_app_begin(); }
int plat_end(void) { return np_app_end(); }
bool plat_slow(void) { return epsilon_slow_model(); }
