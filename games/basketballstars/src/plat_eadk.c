#include "plat.h"
#include "eadk.h"
#include "../../common/epsilon_files.h"
#define NP_SAVES_IMPL
#include "../../common/np_saves.h"
#include <string.h>

uint32_t plat_keys(void) {
  eadk_keyboard_state_t k = eadk_keyboard_scan();
  uint32_t m = 0;
  if (eadk_keyboard_key_down(k, eadk_key_left) || eadk_keyboard_key_down(k, eadk_key_four))   m |= KEY_LEFT;
  if (eadk_keyboard_key_down(k, eadk_key_up) || eadk_keyboard_key_down(k, eadk_key_eight))    m |= KEY_UP;
  if (eadk_keyboard_key_down(k, eadk_key_down) || eadk_keyboard_key_down(k, eadk_key_two))    m |= KEY_DOWN;
  if (eadk_keyboard_key_down(k, eadk_key_right) || eadk_keyboard_key_down(k, eadk_key_six))   m |= KEY_RIGHT;
  if (eadk_keyboard_key_down(k, eadk_key_ok) || eadk_keyboard_key_down(k, eadk_key_exe))
    m |= KEY_OK;
  if (eadk_keyboard_key_down(k, eadk_key_back))   m |= KEY_BACK;
  if (eadk_keyboard_key_down(k, eadk_key_home))   m |= KEY_HOME;
  if (eadk_keyboard_key_down(k, eadk_key_shift)) m |= KEY_SHIFT;
  if (eadk_keyboard_key_down(k, eadk_key_toolbox) || eadk_keyboard_key_down(k, eadk_key_var)) m |= KEY_SUPER;
  if (eadk_keyboard_key_down(k, eadk_key_ln))       m |= KEY_P1_LEFT;
  if (eadk_keyboard_key_down(k, eadk_key_imaginary)) m |= KEY_P1_RIGHT;
  if (eadk_keyboard_key_down(k, eadk_key_xnt))      m |= KEY_P1_UP;
  if (eadk_keyboard_key_down(k, eadk_key_log))      m |= KEY_P1_DOWN;
  if (eadk_keyboard_key_down(k, eadk_key_shift))    m |= KEY_P1_ACT;
  if (eadk_keyboard_key_down(k, eadk_key_alpha))    m |= KEY_P1_SUPER;
  if (eadk_keyboard_key_down(k, eadk_key_backspace)) m |= KEY_P2_SUPER;
  return m;
}

uint64_t plat_ms(void) { return eadk_timing_millis(); }
void plat_sleep_ms(uint32_t ms) { eadk_timing_msleep(ms); }
void plat_wait_vblank(void) { eadk_display_wait_for_vblank(); }

void plat_push_rect(int x, int y, int w, int h, const uint16_t *px) {
  eadk_rect_t r = { (uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h };
  eadk_display_push_rect(r, (const eadk_color_t *)px);
}

void plat_fill_rect(int x, int y, int w, int h, uint16_t col) {
  eadk_rect_t r = { (uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h };
  eadk_display_push_rect_uniform(r, (eadk_color_t)col);
}

bool plat_storage_read(const char *name, void *buf, uint32_t max_len, uint32_t *out_len) {
  uint32_t got = 0;
  const uint8_t *p = ef_read(name, &got);
  if (!p) return false;
  if (got > max_len) got = max_len;
  memcpy(buf, p, got);
  if (out_len) *out_len = got;
  return true;
}

bool plat_storage_write(const char *name, const void *buf, uint32_t len) {
  return ef_write(name, buf, len);
}
