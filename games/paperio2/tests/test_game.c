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
  printf("  [ok] all %d Paper.io 2 sprites verified (logo, mascot, crown)\n", SPR_COUNT);
}

static void test_flood_fill_and_capture(void) {
  Game g;
  game_init(&g);
  game_start(&g, MODE_CLASSIC);
  assert(g.screen == SCR_PLAY && g.pl[0].alive);
  uint16_t start_cells = g.pl[0].cells;
  assert(start_cells > 40);

  /* Drive player out in a clockwise loop at 11.25 trail widths/s (276 Q8) and back home to capture */
  for (int i = 0; i < 62; i++) game_step(&g, KEY_RIGHT);
  assert(g.pl[0].outside);
  for (int i = 0; i < 60; i++) game_step(&g, KEY_DOWN);
  for (int i = 0; i < 68; i++) game_step(&g, KEY_LEFT);
  for (int i = 0; i < 78; i++) {
    game_step(&g, KEY_UP);
    if (!g.pl[0].outside) break;
  }
  assert(g.pl[0].alive);
  assert(!g.pl[0].outside);
  assert(g.pl[0].cells > start_cells + 50);
  draw_frame(&g);
  printf("  [ok] smooth 360 loop & exterior BFS flood-fill capture verified (%u -> %u cells)\n",
         start_cells, g.pl[0].cells);
}

static void test_save_and_py_recovery(void) {
  memset(s_files, 0, sizeof(s_files));
  SaveData a, b;
  save_defaults(&a);
  a.best_pct10 = 842; /* 84.2% */
  a.victories = 2;
  a.best_kills = 9;
  a.total_kills = 41;
  a.skin_id = 6;
  assert(save_store(&a));
  assert(s_files[0].used && strcmp(s_files[0].name, "paperio2_saves.py") == 0);
  assert(!s_files[1].used);
  assert(save_load(&b));
  assert(b.best_pct10 == 842 && b.victories == 2 && b.skin_id == 6);
  s_files[0].data[s_files[0].len / 2] ^= 0xFF;
  memset(&b, 0, sizeof(b));
  assert(!save_load(&b));
  assert(b.best_pct10 == 0 && b.victories == 0);
  printf("  [ok] single-file np_saves.h save & corruption rejection verified\n");
}

static void test_fuzz_and_home_exit(void) {
  uint32_t seed = 0xDEADBEEFu;
  for (int sess = 0; sess < 300; sess++) {
    Game g;
    game_init(&g);
    for (int f = 0; f < 80; f++) {
      seed = seed * 1664525u + 1013904223u;
      uint32_t k = (seed >> 16) & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN | KEY_OK | KEY_BACK);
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
  test_flood_fill_and_capture();
  test_save_and_py_recovery();
  test_fuzz_and_home_exit();
  printf("ALL PAPER.IO 2 TESTS PASSED!\n");
  return 0;
}
