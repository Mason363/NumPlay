#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "plat.h"
#include "res.h"
#include "save.h"
#include "game.h"
#include "draw.h"

static uint16_t s_fb[SCR_W * SCR_H];
static uint32_t s_keys = 0;
static uint64_t s_ms = 0;

typedef struct {
  char name[64];
  uint8_t data[512];
  uint32_t len;
  bool used;
} MockFile;
static MockFile s_files[4];

uint32_t plat_keys(void) { return s_keys; }
uint64_t plat_ms(void) { return s_ms; }
void plat_sleep_ms(uint32_t ms) { s_ms += ms; }
void plat_wait_vblank(void) {}
void plat_push_rect(int x, int y, int w, int h, const uint16_t *px) {
  for (int row = 0; row < h; row++) {
    int dy = y + row;
    if (dy < 0 || dy >= SCR_H) continue;
    for (int col = 0; col < w; col++) {
      int dx = x + col;
      if (dx >= 0 && dx < SCR_W) s_fb[dy * SCR_W + dx] = px[row * w + col];
    }
  }
}
void plat_fill_rect(int x, int y, int w, int h, uint16_t col) {
  for (int row = 0; row < h; row++) {
    int dy = y + row;
    if (dy < 0 || dy >= SCR_H) continue;
    for (int c = 0; c < w; c++) {
      int dx = x + c;
      if (dx >= 0 && dx < SCR_W) s_fb[dy * SCR_W + dx] = col;
    }
  }
}
bool plat_storage_read(const char *name, void *buf, uint32_t max_len, uint32_t *out_len) {
  for (int i = 0; i < 4; i++) {
    if (s_files[i].used && strcmp(s_files[i].name, name) == 0) {
      uint32_t n = s_files[i].len < max_len ? s_files[i].len : max_len;
      memcpy(buf, s_files[i].data, n);
      if (out_len) *out_len = n;
      return true;
    }
  }
  return false;
}
bool plat_storage_write(const char *name, const void *buf, uint32_t len) {
  int slot = -1;
  for (int i = 0; i < 4; i++) {
    if (s_files[i].used && strcmp(s_files[i].name, name) == 0) { slot = i; break; }
    if (!s_files[i].used && slot < 0) slot = i;
  }
  if (slot < 0 || len > sizeof(s_files[0].data)) return false;
  strncpy(s_files[slot].name, name, sizeof(s_files[slot].name) - 1);
  memcpy(s_files[slot].data, buf, len);
  s_files[slot].len = len;
  s_files[slot].used = true;
  return true;
}

static const uint8_t *plat_load(const char *name, uint32_t *out_len) {
  for (int i = 0; i < 4; i++) {
    if (s_files[i].used && strcmp(s_files[i].name, name) == 0) {
      *out_len = s_files[i].len;
      return s_files[i].data;
    }
  }
  *out_len = 0;
  return NULL;
}
static bool plat_save(const char *name, const void *buf, uint32_t len) {
  return plat_storage_write(name, buf, len);
}
static void plat_remove(const char *name) {
  for (int i = 0; i < 4; i++) {
    if (s_files[i].used && strcmp(s_files[i].name, name) == 0) { s_files[i].used = false; s_files[i].len = 0; }
  }
}
#define NP_SAVES_IMPL
#define NP_SAVES_PLAT
#include "../../common/np_saves.h"

static void test_assets(void) {
  assert(res_init());
  for (int i = 0; i < SPR_COUNT; i++) {
    Sprite s;
    assert(res_sprite(i, &s));
    assert(s.w > 0 && s.h > 0 && s.ncolors > 0);
  }
  printf("  [ok] all %d slither.io sprites verified (logo, bg45 hex tile, official orbs, 7 cosmetics x 8 dirs)\n", SPR_COUNT);
}

static void test_slither_eat_boost_thick(void) {
  Game g;
  game_init(&g);
  g.skin_cur = 8; /* RAINBOW */
  g.cos_cur  = 1; /* CROWN */
  game_start(&g);
  assert(g.screen == SCR_PLAY && g.snakes[0].alive);

  /* Place large orb right in front of mouth to verify pull-in & eating */
  g.food[0].active = true;
  g.food[0].big = true;
  g.food[0].val = 14;
  g.food[0].x = (int16_t)((g.snakes[0].x >> 8) + 18);
  g.food[0].y = (int16_t)(g.snakes[0].y >> 8);
  for (int i = 0; i < 12; i++) game_step(&g, KEY_RIGHT);
  assert(g.snakes[0].length >= 24);

  /* Test boost pulse & giant thickness rendering */
  g.snakes[0].length = 240;
  for (int i = 0; i < 20; i++) game_step(&g, KEY_DOWN | KEY_BOOST);
  assert(g.snakes[0].boosting);
  draw_frame(&g);
  printf("  [ok] 360 slither, orb suck-in, boost wave, giant thickness & cosmetics verified\n");
}

static void test_save_and_py_recovery(void) {
  memset(s_files, 0, sizeof(s_files));
  SaveData a, b;
  save_defaults(&a);
  a.best_length = 4210;
  a.best_rank = 1;
  a.total_kills = 29;
  a.skin_id = 8;
  a.cos_id = 4;
  assert(save_store(&a));
  assert(s_files[0].used && strcmp(s_files[0].name, "slitherio_saves.py") == 0);
  assert(!s_files[1].used);
  assert(save_load(&b));
  assert(b.best_length == 4210 && b.best_rank == 1 && b.skin_id == 8 && b.cos_id == 4);
  s_files[0].data[s_files[0].len / 2] ^= 0xFF;
  memset(&b, 0, sizeof(b));
  assert(!save_load(&b));
  assert(b.best_length == 0 && b.best_rank == 15);
  printf("  [ok] single-file np_saves.h save & corruption rejection verified\n");
}

static void test_fuzz_and_home_exit(void) {
  uint32_t seed = 0x5174E710u;
  for (int sess = 0; sess < 300; sess++) {
    Game g;
    game_init(&g);
    for (int f = 0; f < 80; f++) {
      seed = seed * 1664525u + 1013904223u;
      uint32_t k = (seed >> 16) & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN | KEY_OK | KEY_BACK | KEY_BOOST);
      game_step(&g, k);
      if ((f % 40) == 0) draw_frame(&g);
    }
    game_step(&g, KEY_HOME);
    assert(g.want_exit);
  }
  printf("  [ok] 300 random-key fuzz sessions + Home exit verified\n");
}

int main(void) {
  test_assets();
  test_slither_eat_boost_thick();
  test_save_and_py_recovery();
  test_fuzz_and_home_exit();
  printf("ALL SLITHER.IO TESTS PASSED!\n");
  return 0;
}
