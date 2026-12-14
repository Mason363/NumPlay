#include "plat.h"
#include "res.h"
#include "game.h"
#include "draw.h"
#include "../../common/epsilon_app.h"

#ifndef NP_PORT
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "Paper.io 2";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif

volatile uint32_t perf_frames = 0;
volatile uint32_t perf_max    = 0;
volatile uint32_t perf_slow   = 0;

static Game g_game;

int main(void) {
  np_app_begin();
  if (!res_init()) {
    np_app_end();
    return 1;
  }
  game_init(&g_game);

  const uint32_t frame_ms = 16; /* 60 Hz */
  uint64_t next_t = plat_ms();

  while (!g_game.want_exit) {
    uint64_t t0 = plat_ms();
    uint32_t keys = plat_keys();
    game_step(&g_game, keys);
    if (g_game.want_exit) break;

    draw_frame(&g_game);
    plat_wait_vblank();
    uint64_t dt = plat_ms() - t0;
    perf_frames++;
    if ((uint32_t)dt > perf_max) perf_max = (uint32_t)dt;
    if (dt > 33) perf_slow++;

    next_t += frame_ms;
    uint64_t now = plat_ms();
    if (now < next_t) {
      plat_sleep_ms((uint32_t)(next_t - now));
    } else if (now > next_t + 64) {
      next_t = now;
    }
  }

  np_app_end();
  return 0;
}
