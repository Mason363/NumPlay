#include "plat.h"
#include "res.h"
#include "game.h"
#include "draw.h"
#include "../../common/epsilon_app.h"

#ifndef NP_PORT
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "Basketball Stars";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif

/* Performance instrumentation globals read by tools/emu.py */
volatile uint32_t perf_frames = 0;
volatile uint32_t perf_max    = 0;
volatile uint32_t perf_slow   = 0;

static Game g_game;

/* The original's fixed 25 ms step, with catch-up of up to four steps when a frame runs long. */
int main(void) {
  np_app_begin();
  if (!res_init()) {
    np_app_end();
    return 1;
  }
  game_init(&g_game);
  uint64_t acc = 0, last = plat_ms();
  while (!g_game.want_exit) {
    uint64_t now = plat_ms();
    acc += now - last;
    last = now;
    if (acc > 100) acc = 100;
    if (acc < 25) {
      plat_sleep_ms((uint32_t)(25 - acc));
      continue;
    }
    uint32_t keys = plat_keys();
    uint64_t t0 = plat_ms();
    while (acc >= 25 && !g_game.want_exit) {
      game_frame(&g_game, keys);
      acc -= 25;
    }
    if (g_game.want_exit) break;
    draw_frame(&g_game);
    uint64_t dt = plat_ms() - t0;
    perf_frames++;
    if ((uint32_t)dt > perf_max) perf_max = (uint32_t)dt;
    if (dt > 33) perf_slow++;
  }
  np_app_end();
  return 0;
}
