#include <string.h>
#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#include "plat.h"

#define KEY(k) ((uint64_t)1 << (k))

uint32_t plat_keys(void) {
  uint64_t s = eadk_keyboard_scan();
  uint32_t m = 0;
  if (s & (KEY(eadk_key_left) | KEY(eadk_key_four)))  m |= KEY_LEFT;
  if (s & (KEY(eadk_key_up) | KEY(eadk_key_eight)))   m |= KEY_UP;
  if (s & (KEY(eadk_key_down) | KEY(eadk_key_two)))   m |= KEY_DOWN;
  if (s & (KEY(eadk_key_right) | KEY(eadk_key_six)))  m |= KEY_RIGHT;
  if (s & (KEY(eadk_key_ok) | KEY(eadk_key_exe)))     m |= KEY_OK;
  if (s & (KEY(eadk_key_back) | KEY(eadk_key_backspace))) m |= KEY_BACK;
  if (s & KEY(eadk_key_home)) m |= KEY_HOME;
  if (s & KEY(eadk_key_shift))   m |= KEY_SHIFT;
  if (s & KEY(eadk_key_alpha))   m |= KEY_ALPHA;
  if (s & (KEY(eadk_key_toolbox) | KEY(eadk_key_var))) m |= KEY_TOOLBOX;
  return m;
}

uint32_t plat_millis(void) { return (uint32_t)eadk_timing_millis(); }
void plat_msleep(uint32_t ms) { eadk_timing_msleep(ms); }
void np_push(int x, int y, int w, int h, const uint16_t *px) {
  eadk_display_push_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, (const eadk_color_t *)px);
}

bool plat_storage_read(const char *name, void *dst, size_t max_len, size_t *out_len) {
  uint32_t len = 0;
  const uint8_t *p = ef_read(name, &len);
  if (!p) return false;
  if (len > max_len) len = (uint32_t)max_len;
  memcpy(dst, p, len);
  if (out_len) *out_len = len;
  return true;
}

bool plat_storage_write(const char *name, const void *src, size_t len) {
  return ef_write(name, src, (uint32_t)len);
}
