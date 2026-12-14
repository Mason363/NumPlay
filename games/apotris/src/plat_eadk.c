/* The calculator: EADK display, keyboard, time and files. */
#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#define NP_SAVES_IMPL
#include "../../common/np_saves.h"
#include "plat.h"

#if defined(__ELF__) && !defined(NP_PORT) /* (another target: platform/port.mk names the app; the simulator) */
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "Apotris";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif

bool plat_in_numplay(void) { return numplay_launcher != NULL; }

#define KEY(k) ((uint64_t)1 << (k))

uint32_t plat_keys(void) {
  uint64_t k = eadk_keyboard_scan();
  uint32_t r = 0;
  if (k & (KEY(eadk_key_left) | KEY(eadk_key_four))) r |= K_LEFT;
  if (k & (KEY(eadk_key_right) | KEY(eadk_key_six))) r |= K_RIGHT;
  if (k & (KEY(eadk_key_up) | KEY(eadk_key_eight))) r |= K_UP;
  if (k & (KEY(eadk_key_down) | KEY(eadk_key_two))) r |= K_DOWN;
  if (k & (KEY(eadk_key_ok) | KEY(eadk_key_exe))) r |= K_OK;
  if (k & KEY(eadk_key_nine)) r |= K_CW;
  if (k & (KEY(eadk_key_toolbox) | KEY(eadk_key_seven))) r |= K_CCW;
  if (k & (KEY(eadk_key_xnt) | KEY(eadk_key_three))) r |= K_180;
  if (k & (KEY(eadk_key_backspace) | KEY(eadk_key_one))) r |= K_HOLD;
  if (k & (KEY(eadk_key_var) | KEY(eadk_key_five))) r |= K_ZONE;
  if (k & KEY(eadk_key_back)) r |= K_BACK;
  if (k & KEY(eadk_key_home)) r |= K_HOME;
  return r;
}

uint32_t plat_millis(void) { return (uint32_t)eadk_timing_millis(); }
void plat_sleep(uint32_t ms) { eadk_timing_msleep(ms); }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  eadk_display_push_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, (const eadk_color_t *)px);
}
void plat_begin(void) { np_app_begin(); }
int plat_end(void) { return np_app_end(); }
