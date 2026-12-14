/* Zombie Tsunami for the NumWorks calculator.
 *
 * Inspired by Zombie Tsunami by Mobigame, not affiliated with them. Part of NumPlay. */
#include "draw.h"
#include "plat.h"
#include "save.h"
#include "ui.h"

#ifndef HOST
uint32_t perf_frames __attribute__((used));
uint32_t perf_max __attribute__((used));
uint32_t perf_slow __attribute__((used));

void np_push(int x, int y, int w, int h, const color_t *px) { plat_push(x, y, w, h, px); }

int main(void) {
  uint64_t strip[SCREEN_W * STRIP_H * 2 / 8];
  uint64_t scratch[SAVE_SCRATCH / 8];
  plat_begin();
  ui_init((uint16_t *)strip, scratch);
  for (;;) {
    uint32_t now = plat_millis();
    if (!ui_frame(plat_keys(), now)) break;
    if (ui_dirty()) {
      uint32_t t0 = plat_millis();
      ui_draw();
      uint32_t dt = plat_millis() - t0;
      if (dt > perf_max && perf_frames > 30) perf_max = dt;
      if (dt > 33) perf_slow++;
      perf_frames++;
    } else {
      plat_sleep(5);
    }
  }
  return plat_end();
}
#endif
