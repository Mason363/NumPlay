/* The calculator: EADK display, keyboard, time and files.
 *
 * The keys are as Options > Controls has them (gui.c, keys_of). */
#include <eadk.h>
#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#define NP_SAVES_IMPL
#include "../../common/np_saves.h"
#include "nb.h"

/* The NumWorks's keys are a matrix of rows of six (a key's number: its row x 6 + its column) with nothing to stop
 * three keys held at three corners of a rectangle from reading the fourth as held too: Sneak (alpha) with the camera's
 * Up and Right opened the inventory (var), Jump (shift) with Down and Left dropped the item (x,n,t)
 * (Mason363/NumPlay#547). Which of the corners is pressed can't be told, so a key that comes with such a rectangle
 * is left out unless it's an arrow (the camera, the keys most held together); one held before stays. */
static uint64_t keys_held(void) {
  uint64_t raw = eadk_keyboard_scan();
#ifndef NP_PORT /* (the other calculators' keys are their own) */
  static uint64_t before;
  uint64_t out = raw;
  for (int r1 = 0; r1 < 9; r1++) {
    unsigned a = (unsigned)(raw >> (6 * r1)) & 63;
    for (int r2 = r1 + 1; a & (a - 1) && r2 < 9; r2++) {
      unsigned both = a & ((unsigned)(raw >> (6 * r2)) & 63);
      if (!(both & (both - 1))) continue; /* (fewer than two columns in common) */
      uint64_t corners = ((uint64_t)both << (6 * r1) | (uint64_t)both << (6 * r2)) & ~before;
      out &= ~(corners & ~(uint64_t)0xF);
    }
  }
  before = out;
  return out;
#else
  return raw;
#endif
}

uint32_t plat_keys(void) { return keys_of(keys_held()); }

uint64_t plat_scan(void) { return keys_held(); }
uint32_t plat_millis(void) { return (uint32_t)eadk_timing_millis(); }
void plat_sleep(uint32_t ms) { eadk_timing_msleep(ms); }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  eadk_display_push_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, px);
}
void plat_pull(int x, int y, int w, int h, uint16_t *px) {
  eadk_display_pull_rect((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h}, px);
}
/* (no room: the copies of the saves, only copies, make way for the saves themselves; numplay_saves.py holds other
 * games' saves, only NumBlocks' lines go) */
static void drop_copies(void) {
  ef_remove("numblocks_saves.py");
  np_save_drop_lines(NP_SAVES_NUMPLAY, "nb");
}
bool plat_save(const char *name, const void *data, uint32_t len) {
  if (ef_write(name, data, len)) return true;
  drop_copies();
  return ef_write(name, data, len);
}
uint8_t *plat_save_open(const char *name, uint32_t len) {
  uint32_t n;
  return ef_write(name, NULL, len) ? (uint8_t *)(uintptr_t)ef_read(name, &n) : NULL;
}
void plat_save_close(const char *name) { (void)name; }
uint8_t *plat_save_grow(const char *name, uint32_t len) {
  uint8_t *p = ef_resize(name, len);
  if (p) return p;
  drop_copies();
  return ef_resize(name, len);
}
void plat_save_done(const char *name, uint32_t len) { ef_resize(name, len); }
bool plat_record(int i, char *name, int max) {
  ef_fs_t fs;
  if (!ef_open(&fs)) return false;
  int end = ef_end(&fs);
  for (uint32_t p = 0; end >= 0 && (int)p < end; p += ef_rd16(fs.buf + p))
    if (i-- == 0) {
      const char *n = (const char *)fs.buf + p + 2;
      int k = 0;
      for (; n[k] && k < max - 1; k++) name[k] = n[k];
      name[k] = 0;
      return true;
    }
  return false;
}
bool plat_in_launcher(void) { return numplay_launcher != NULL; }
const uint8_t *plat_load(const char *name, uint32_t *len) { return ef_read(name, len); }

/* removes every record whose name starts with `prefix` */
void plat_remove_prefix(const char *prefix) {
  for (bool again = true; again;) {
    again = false;
    ef_fs_t fs;
    if (!ef_open(&fs)) return;
    int end = ef_end(&fs);
    if (end < 0) return;
    for (uint32_t p = 0; (int)p < end; p += ef_rd16(fs.buf + p)) {
      const char *n = (const char *)fs.buf + p + 2;
      uint32_t i = 0;
      while (prefix[i] && n[i] == prefix[i]) i++;
      if (!prefix[i]) {
        char name[40];
        uint32_t k = 0;
        while (n[k] && k < sizeof name - 1) name[k] = n[k], k++;
        name[k] = 0;
        if (!ef_remove(name)) return;
        again = true;   /* records moved: start over */
        break;
      }
    }
  }
}

/* bytes left in the calculator's storage */
uint32_t plat_storage_free(void) {
  ef_fs_t fs;
  if (!ef_open(&fs)) return 0;
  int end = ef_end(&fs);
  return end < 0 ? 0 : fs.size - (uint32_t)end - 2;
}
void plat_begin(void) { np_app_begin(); }
int plat_end(void) { return np_app_end(); }
