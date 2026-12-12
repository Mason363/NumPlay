/* The calculator: EADK display, keyboard, time and files. */
#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#if defined(NP_PORT) && defined(__sh__) /* (the fx-CG50: no installer takes files away, and its add-in's 2 MB has
                                         * little room: the saves files of their own) */
#define NP_SAVES_FILES
#endif
#define NP_SAVES_IMPL
#include "../../common/np_saves.h"
#include "hk.h"

#define KEY(k) ((uint64_t)1 << (k))

uint32_t plat_keys(void) {
  uint64_t k = eadk_keyboard_scan();
  uint32_t r = 0;
  if (k & KEY(eadk_key_left)) r |= K_LEFT;
  if (k & KEY(eadk_key_right)) r |= K_RIGHT;
  if (k & KEY(eadk_key_up)) r |= K_UP;
  if (k & KEY(eadk_key_down)) r |= K_DOWN;
  if (k & KEY(eadk_key_ok)) r |= K_JUMP | K_OK;
  if (k & KEY(eadk_key_back)) r |= K_ATTACK | K_BACK;
  if (k & KEY(eadk_key_shift)) r |= K_DASH;
  if (k & KEY(eadk_key_alpha)) r |= K_SPELL | K_FOCUS;
  if (k & KEY(eadk_key_exe)) r |= K_OK;
  if (k & KEY(eadk_key_backspace)) r |= K_PAUSE;
  if (k & KEY(eadk_key_toolbox)) r |= K_INV;
  if (k & KEY(eadk_key_var)) r |= K_MAP;
  if (k & KEY(eadk_key_home)) r |= K_HOME;
  if (k) r |= K_ANY;
  return r;
}

uint32_t plat_millis(void) { return (uint32_t)eadk_timing_millis(); }
void plat_sleep(uint32_t ms) { eadk_timing_msleep(ms); }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  eadk_display_push_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, px);
}
void plat_fill(int x, int y, int w, int h, uint16_t c) {
  if (w > 0 && h > 0) eadk_display_push_rect_uniform((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, c);
}
bool plat_save(const char *name, const void *data, uint32_t len) { return ef_write(name, data, len); }
const uint8_t *plat_load(const char *name, uint32_t *len) { return ef_read(name, len); }
bool plat_remove(const char *name) { return ef_remove(name); }
void plat_begin(void) { np_app_begin(); }
int plat_end(void) { return np_app_end(); }
