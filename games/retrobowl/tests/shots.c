/* Plays Retro Bowl on the computer from a key script and saves screens: build/shots ok down ok shot:name wait:60 ...
 * Each key is pressed for 3 steps and let go for 3; wait:N runs N steps (60 a second) with no key, hold:key:N holds a
 * key for N steps. shot:name writes build/shots/name.ppm. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"
#include "plat.h"
#include "ui.h"
#include "save.h"
#include "game.h"
#include "league.h"

static uint16_t fb[SCREEN_W * SCREEN_H];
static uint32_t ms;
static uint8_t store[2][8192];
static uint32_t len[2];

void *np_alloc(uint32_t n) { return calloc(1, n); }
void np_push(int x, int y, int w, int h, const color_t *px) { plat_push(x, y, w, h, px); }
uint32_t plat_keys(void) { return 0; }
uint32_t plat_millis(void) { return ms; }
void plat_sleep(uint32_t t) { ms += t; }
void plat_push(int x, int y, int w, int h, const uint16_t *px) {
  for (int r = 0; r < h; r++) memcpy(&fb[(y + r) * SCREEN_W + x], px + r * w, (size_t)w * 2);
}
static int slot(const char *name) { return strcmp(name, RB_SAVE_NAME) == 0 ? 0 : strcmp(name, RB_COPY_NAME) == 0 ? 1 : -1; }
bool plat_save(const char *name, const void *data, uint32_t n) {
  int s = slot(name);
  if (s < 0 || n > sizeof store[s]) return false;
  memcpy(store[s], data, n);
  len[s] = n;
  return true;
}
const uint8_t *plat_load(const char *name, uint32_t *n) {
  int s = slot(name);
  if (s < 0 || !len[s]) { *n = 0; return NULL; }
  *n = len[s];
  return store[s];
}
void plat_begin(void) {}
int plat_end(void) { return 0; }

static void step(uint32_t k) {
  ms += 17;
  ui_frame(k, ms);
  if (ui_dirty()) ui_draw();
}

static uint32_t key(const char *s) {
  static const struct { const char *n; uint32_t b; } K[] = {
      {"ok", KB_OK}, {"up", KB_UP}, {"down", KB_DOWN}, {"left", KB_LEFT}, {"right", KB_RIGHT}, {"back", KB_BACK},
      {"shift", KB_SHIFT}, {"alpha", KB_ALPHA}, {"tool", KB_TOOL}, {"home", KB_HOME}};
  for (unsigned i = 0; i < sizeof K / sizeof *K; i++)
    if (!strcmp(s, K[i].n)) return K[i].b;
  fprintf(stderr, "unknown key %s\n", s);
  exit(1);
}

static void shot(const char *name) {
  char p[256];
  snprintf(p, sizeof p, "build/shots/%s.ppm", name);
  FILE *f = fopen(p, "wb");
  if (!f) { perror(p); exit(1); }
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    uint16_t c = fb[i];
    unsigned char rgb[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

int main(int argc, char **argv) {
  static uint16_t strip[SCREEN_W * STRIP_H * 2];
  static uint64_t scratch[SAVE_SCRATCH / 8];
  ui_init(strip, scratch);
  for (int i = 0; i < 10; i++) step(0);
  for (int a = 1; a < argc; a++) {
    const char *s = argv[a];
    if (!strncmp(s, "shot:", 5)) shot(s + 5);
    else if (!strncmp(s, "auto:", 5)) { /* auto:N:K:prefix: K times OK, N steps, a shot */
      int n = 0, k = 0;
      char pre[32] = "z";
      sscanf(s + 5, "%d:%d:%31s", &n, &k, pre);
      for (int i = 0; i < k; i++) {
        for (int j = 0; j < 3; j++) step(KB_OK);
        for (int j = 0; j < n; j++) step(j > 10 && j < 30 ? KB_RIGHT : 0);
        char nm[48];
        snprintf(nm, sizeof nm, "%s%03d", pre, i);
        shot(nm);
      }
    }
    else if (!strncmp(s, "spot:", 5) && m.c) game_spot((float)atoi(s + 5), 1);
    else if (!strncmp(s, "phase:", 6)) { m.phase = atoi(s + 6); m.t = 0; m.choice = CH_4TH; m.choice_sel = 0; }
    else if (!strncmp(s, "wait:", 5)) for (int n = atoi(s + 5); n > 0; n--) step(0);
    else if (!strncmp(s, "hold:", 5)) {
      char k[16];
      int n = 0;
      sscanf(s + 5, "%15[^:]:%d", k, &n);
      uint32_t b = key(k);
      for (; n > 0; n--) step(b);
      for (int i = 0; i < 3; i++) step(0);
    } else {
      uint32_t b = key(s);
      for (int i = 0; i < 3; i++) step(b);
      for (int i = 0; i < 3; i++) step(0);
    }
  }
  return 0;
}
