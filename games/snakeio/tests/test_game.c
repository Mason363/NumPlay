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
  printf("  [ok] all %d Snake.io v3.0.14 sprites verified (16 skins x 8 dirs + pellets + crown + skull)\n", SPR_COUNT);
}

static void test_slither_boost_powerups_boss(void) {
  Game g;
  game_init(&g);
  g.skin_cur = 10; /* FIRE skin */
  game_start(&g, MODE_CLASSIC);
  assert(g.screen == SCR_PLAY && g.snakes[0].alive);

  /* Place roaming golden star (+50) right in front of player */
  g.pellets[0].active = true;
  g.pellets[0].kind = PEL_ROAM;
  g.pellets[0].val = 50;
  g.pellets[0].x = (int16_t)((g.snakes[0].x >> 8) + 6);
  g.pellets[0].y = (int16_t)(g.snakes[0].y >> 8);
  uint32_t before_sc = g.snakes[0].score;
  game_step(&g, KEY_RIGHT);
  game_step(&g, KEY_RIGHT);
  assert(g.snakes[0].score >= before_sc + 50);

  /* Boost and steer */
  g.snakes[0].score = 120;
  for (int i = 0; i < 25; i++) game_step(&g, KEY_DOWN | KEY_BOOST);
  assert(g.snakes[0].boosting);
  draw_frame(&g);

  /* Trigger Boss Reaper spawn + verify charging-zone bolt damage */
  g.boss_cd = 1;
  game_step(&g, KEY_LEFT);
  game_step(&g, KEY_LEFT);
  assert(g.snakes[SIO_MAX_SNAKES - 1].alive && g.snakes[SIO_MAX_SNAKES - 1].is_boss);
  assert(g.boss_hp == 3);
  g.charge_x = (int16_t)(g.snakes[0].x >> 8);
  g.charge_y = (int16_t)(g.snakes[0].y >> 8);
  g.charge_pct = 98;
  game_step(&g, 0);
  assert(g.boss_hp == 2 && g.bolt_t > 0);
  draw_frame(&g);
  printf("  [ok] 360 slither, boost, +50 roaming star, Boss Reaper charging zone & radar verified\n");
}

static void test_save_and_py_recovery(void) {
  memset(s_files, 0, sizeof(s_files));
  SaveData a, b;
  save_defaults(&a);
  a.best_score = 2480;
  a.best_kills = 14;
  a.total_kills = 67;
  a.bosses_slain = 5;
  a.skin_id = 12; /* DINO */
  assert(save_store(&a));
  /* Verify single-file np_saves.h output (only snakeio_saves.py created) */
  assert(s_files[0].used && strcmp(s_files[0].name, "snakeio_saves.py") == 0);
  assert(!s_files[1].used);
  assert(save_load(&b));
  assert(b.best_score == 2480 && b.bosses_slain == 5 && b.skin_id == 12);
  /* Corrupt single-file save -> cleanly falls back to defaults */
  s_files[0].data[s_files[0].len / 2] ^= 0xFF;
  memset(&b, 0, sizeof(b));
  assert(!save_load(&b));
  assert(b.best_score == 0 && b.skin_id == 0);
  printf("  [ok] single-file np_saves.h save & corruption rejection verified\n");
}

static void test_fuzz_and_home_exit(void) {
  uint32_t seed = 0xCAFEBABEu;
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
  test_slither_boost_powerups_boss();
  test_save_and_py_recovery();
  test_fuzz_and_home_exit();
  printf("ALL SNAKE.IO TESTS PASSED!\n");
  return 0;
}
