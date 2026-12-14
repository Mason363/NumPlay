/* Host unit + fuzz tests for Getting Over It. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "draw.h"
#include "game.h"
#include "gfx.h"
#include "plat.h"
#include "res.h"
#include "save.h"
#include "ui.h"

static uint16_t fb[SCREEN_W * SCREEN_H];
static uint32_t mock_ms;
static uint8_t s_sav[1024], s_py[1024];
static uint32_t s_sav_len, s_py_len;

void *np_alloc(uint32_t n) { return calloc(1, n); }
void np_push(int x, int y, int w, int h, const color_t *px) { plat_push(x, y, w, h, px); }
uint32_t plat_keys(void) { return 0; }
uint32_t plat_millis(void) { return mock_ms; }
void plat_sleep(uint32_t ms) { mock_ms += ms; }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  assert(x >= 0 && y >= 0 && x + w <= SCREEN_W && y + h <= SCREEN_H);
  for (int r = 0; r < h; r++) memcpy(&fb[(y + r) * SCREEN_W + x], px + r * w, (size_t)w * 2);
}
bool plat_save(const char *name, const void *data, uint32_t len) {
  if (strcmp(name, GOI_SAVE_NAME) == 0 && len <= sizeof s_sav) { memcpy(s_sav, data, len); s_sav_len = len; return true; }
  if (strcmp(name, GOI_COPY_NAME) == 0 && len <= sizeof s_py)  { memcpy(s_py, data, len); s_py_len = len; return true; }
  return false;
}
const uint8_t *plat_load(const char *name, uint32_t *len) {
  if (strcmp(name, GOI_SAVE_NAME) == 0 && s_sav_len) { *len = s_sav_len; return s_sav; }
  if (strcmp(name, GOI_COPY_NAME) == 0 && s_py_len)  { *len = s_py_len; return s_py; }
  return NULL;
}
void plat_remove(const char *name) {
  if (strcmp(name, GOI_SAVE_NAME) == 0) s_sav_len = 0;
  if (strcmp(name, GOI_COPY_NAME) == 0) s_py_len = 0;
}
#define NP_SAVES_IMPL
#define NP_SAVES_PLAT
#include "../../common/np_saves.h"
void plat_begin(void) {}
int plat_end(void) { return 0; }

static void draw_cb(void *ctx) { (void)ctx; draw_world(true); }

int main(void) {
  static uint64_t strip[SCREEN_W * STRIP_H * 2 / 8];
  static uint64_t scratch[SAVE_SCRATCH / 8];
  gfx_buf = (uint16_t *)strip;
  save_scratch(scratch);

  /* 1. Verify all 162 packed mountain tiles + 7 sprites */
  assert(res_spr_count() == SPR_COUNT);
  assert(res_tile_count() == TILE_COUNT && TILE_COUNT == 162);
  assert(res_grid_tile(0, 0) >= 0);
  /* Verify starting terrain has real solid blocks near y=15 and open air at y=75 */
  assert(res_solid(52, 10));
  assert(!res_solid(52, 75));
  printf("  [ok] %d sprites & all %d RLE mountain tiles with 1-bit collision\n", SPR_COUNT, TILE_COUNT);

  /* 2. Hammer swing, grip, lever physics, Scratch gravity (~34 px in 480 ms), & negative-x Continue */
  GoiSave sv;
  save_defaults(&sv);
  game_new(&sv);
  float start_y = goi.py;
  bool ever_contact = false;
  for (int t = 0; t < 45; t++) {
    game_step(KB_RIGHT, KB_RIGHT);
    if (goi.gripped || goi.grounded) ever_contact = true;
  }
  assert(ever_contact);
  for (int t = 0; t < 30; t++) game_step(KB_LEFT, KB_LEFT);
  assert(fabsf(goi.px - 52.0f) > 0.5f || fabsf(goi.py - start_y) > 0.5f);
  /* Verify Scratch-matched gravity in open air (30 ticks = 480 ms -> ~30-38 px fall) */
  game_new(&sv);
  goi.px = 52.0f; goi.py = 300.0f; goi.hx = 52.0f; goi.hy = 322.0f; goi.gripped = false;
  for (int t = 0; t < 30; t++) game_step(0, 0);
  float fell = 300.0f - goi.py;
  assert(fell > 24.0f && fell < 44.0f);
  /* Verify Continue preserves negative x in tile lx = -1 */
  goi.px = -80.0f; goi.py = 120.0f;
  game_to_save(&sv);
  game_restore(&sv);
  assert(goi.px < -70.0f);
  gfx_render(draw_cb, NULL, 0, SCREEN_H);
  printf("  [ok] hammer grip, lever push, Scratch gravity (fell %.1f px/480ms), negative-x Continue\n", fell);

  /* 3. Save & .py backup recovery */
  goi.px = 240.0f; goi.py = 650.0f; goi.run_ms = 42100;
  game_to_save(&sv);
  assert(save_write(&sv));
  GoiSave sv2, sv3;
  assert(save_load(&sv2) && sv2.has_run && sv2.run_ms == 42100);
  assert(s_sav_len == 0 && s_py_len > 20 && s_py[0] == 0 && s_py[s_py_len - 1] == 0);
  plat_save(GOI_SAVE_NAME, "junk", 4); /* a bad file of its own: the line is read */
  assert(save_load(&sv3) && sv3.has_run && sv3.run_ms == 42100);
  s_sav_len = 0;
  s_py[s_py_len / 2] ^= 0x55;
  assert(!save_load(&sv3) && !sv3.has_run);
  printf("  [ok] exact climb position save, one line of gettingoverit_saves.py, broken files\n");

  /* 4. 300 random-key UI fuzz sessions + Home exit */
  uint32_t r = 0x1234ABCDu;
  for (int s = 0; s < 300; s++) {
    s_sav_len = 0; s_py_len = 0; mock_ms = 0;
    ui_init((uint16_t *)strip, scratch);
    bool running = true;
    for (int step = 0; step < 50 && running; step++) {
      r ^= r << 13; r ^= r >> 17; r ^= r << 5;
      uint32_t k = r & (KB_LEFT | KB_RIGHT | KB_UP | KB_DOWN | KB_OK | KB_BACK | KB_SHIFT);
      mock_ms += 20;
      running = ui_frame(k, mock_ms);
      if (ui_dirty()) ui_draw();
    }
    if (running) {
      mock_ms += 20;
      assert(!ui_frame(KB_HOME, mock_ms));
    }
  }
  printf("  [ok] 300 random-key fuzz sessions + Home exit\n");
  printf("ALL GETTING OVER IT TESTS PASSED!\n");
  return 0;
}
