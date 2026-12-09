/* Ragdoll Archers for the NumWorks calculator.
 *
 * Inspired by Ragdoll Archers by Ericetto, not affiliated with them. Made by Mason Chen as part of
 * NumPlay; the physics is Box2D by Erin Catto. */
#include "draw.h"
#include "plat.h"
#include "save.h"
#include "ui.h"
#include "world.h"

#ifndef HOST
uint32_t perf_frames __attribute__((used));
uint32_t perf_max __attribute__((used));
uint32_t perf_slow __attribute__((used));
uint32_t perf_step_max __attribute__((used));

void np_push(int x, int y, int w, int h, const color_t *px) { plat_push(x, y, w, h, px); }
extern char _heap_start[], _heap_end[];

int main(void) {
  uint64_t strip[SCREEN_W * STRIP_H * 2 / 8];
  uint64_t scratch[SAVE_SCRATCH / 8];
  plat_begin();
  /* Leave 28 KB margin on heap for Box2D per-step islands and broadphase growth */
  b2_heap_limit = (long)(_heap_end - _heap_start) - 28672;
  ui_init((uint16_t *)strip, scratch);
  for (;;) {
    uint32_t now = plat_millis();
    if (!ui_frame(plat_keys(), now)) break;
    if (ui_dirty()) {
      uint32_t t0 = plat_millis();
      ui_draw();
      uint32_t dt = plat_millis() - t0;
      if (dt > perf_max && perf_frames > 30) perf_max = dt;
      if (t0 - now + dt > 33) perf_slow++;
      if (t0 - now + dt > perf_step_max && perf_frames > 30) perf_step_max = t0 - now + dt;
      perf_frames++;
    } else {
      plat_sleep(5);
    }
  }
  return plat_end();
}
#endif
