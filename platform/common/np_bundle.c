/* NumPlay on the TI-Nspire and the Casio fx-CG50: the games in one file, behind the NumWorks's home screen
 * (launcher/src/home.c). tools/bundle.py makes each game a module of its own (its main renamed np_<game>_main, its
 * symbols kept to itself) and the table of them (np_games, np_bundle_games). Before a game starts, its RAM is as the
 * calculator gives an app: its data as first loaded, its bss zero (on the Casio every game's RAM is in one place, its
 * data's image in the add-in), its C++ constructors run. What it allocated and didn't free is freed when it ends. */
#include <stdlib.h>
#include <string.h>
#include <eadk.h>
#include "np.h"
#include "np_port.h"

typedef struct {
  const char *files;                    /* the game's files' name */
  uint8_t *data, *data_end, *bss, *bss_end;
  const uint8_t *init;                  /* its data's image (NULL: kept here when NumPlay starts) */
  void (*const *ctors)(void), (*const *ctors_end)(void);
} np_bundle_game_t;
extern const np_bundle_game_t np_bundle_games[];

/* ---- what a game allocates: its calls to malloc come here (tools/bundle.py renames them) */
#ifndef NP_TRACK
#define NP_TRACK 16384
#endif
static void *track[NP_TRACK]; /* (open addressing; (void *)1 a removed one) */
static unsigned tracked;
static unsigned slot(void *p) { return (unsigned)(((uintptr_t)p >> 3) * 2654435761u) % NP_TRACK; }
static void track_add(void *p) {
  if (!p || tracked >= NP_TRACK * 3 / 4) return; /* (full: left to the game) */
  unsigned i = slot(p);
  while (track[i] && track[i] != (void *)1) i = (i + 1) % NP_TRACK;
  track[i] = p, tracked++;
}
static void track_remove(void *p) {
  if (!p) return;
  for (unsigned i = slot(p), n = 0; track[i] && n < NP_TRACK; i = (i + 1) % NP_TRACK, n++)
    if (track[i] == p) {
      track[i] = (void *)1, tracked--;
      return;
    }
}
void *np_game_malloc(size_t n) {
  void *p = malloc(n);
  track_add(p);
  return p;
}
void *np_game_calloc(size_t n, size_t s) {
  void *p = calloc(n, s);
  track_add(p);
  return p;
}
void *np_game_realloc(void *p, size_t n) {
  void *q = realloc(p, n);
  if (q || !n) track_remove(p), track_add(q);
  return q;
}
void np_game_free(void *p) {
  track_remove(p);
  free(p);
}
static void free_leftovers(void) {
  for (unsigned i = 0; i < NP_TRACK; i++) {
    if (track[i] && track[i] != (void *)1) free(track[i]);
    track[i] = NULL;
  }
  tracked = 0;
}

/* ---- the games */
bool np_game_installed(int i) { return i >= 0 && i < np_game_count; }
uint32_t np_game_size(int i) { return np_games[i].est_size; }
uint32_t np_game_ram_missing(int i) { return 0; }

static uint8_t *first_data[NP_MAX_GAMES]; /* (the Nspire: each game's data as loaded) */
static void keep_data(void) {
  for (int i = 0; i < np_game_count; i++) {
    const np_bundle_game_t *b = &np_bundle_games[i];
    size_t n = (size_t)(b->data_end - b->data);
    if (!b->init && n && (first_data[i] = malloc(n))) memcpy(first_data[i], b->data, n);
  }
}

void np_game_run(int i) {
  const np_bundle_game_t *b = &np_bundle_games[i];
  const uint8_t *init = b->init ? b->init : first_data[i];
  size_t n = (size_t)(b->data_end - b->data);
  if (n && !init) return; /* (no copy of its data: the Nspire's RAM was full) */
  np_bundle_game(b->files);
  if (n) memcpy(b->data, init, n);
  memset(b->bss, 0, (size_t)(b->bss_end - b->bss));
  for (void (*const *c)(void) = b->ctors; c < b->ctors_end; c++) (*c)();
  np_games[i].main();
  free_leftovers();
}

/* ---- NumPlay's own file: the home screen's background (a record, as the games keep theirs) */
#define BG_NAME "numplay.bg"
static uint8_t *bg_record(uint32_t *end) {
  uint32_t size, at = 0;
  uint8_t *s = np_storage(&size);
  uint8_t *found = NULL;
  while (at + 2 <= size) {
    uint32_t n = s[at] | s[at + 1] << 8;
    if (!n) break;
    if (!strcmp((const char *)s + at + 2, BG_NAME)) found = s + at;
    at += n;
  }
  *end = at;
  return found;
}
bool np_bg_load(int *mode) {
  uint32_t end;
  uint8_t *r = bg_record(&end);
  if (!r) return false;
  *mode = r[2 + sizeof BG_NAME];
  return true;
}
bool np_bg_save(int mode) {
  uint32_t end, size;
  uint8_t *s = np_storage(&size), *r = bg_record(&end);
  if (!r) {
    uint32_t n = 2 + sizeof BG_NAME + 1;
    if (end + n + 2 > size) return false;
    r = s + end;
    r[0] = (uint8_t)n, r[1] = 0;
    memcpy(r + 2, BG_NAME, sizeof BG_NAME);
    r[n] = r[n + 1] = 0;
  }
  r[2 + sizeof BG_NAME] = (uint8_t)mode;
  np_storage_changed();
  return true;
}

int main(int argc, char **argv) {
  np_bundle_start(argc > 0 ? argv[0] : NULL);
  np_bundle_game("numplay");
  np_begin();
  keep_data();
  np_wait_release();
  int selected = 0;
  bool returning = false;
  for (;;) {
    int r = np_home(&selected, returning);
    if (r < 0) break;
    np_game_run(r);
    /* Home in a game goes all the way home, as on the NumWorks */
    bool home = np_bundle_keys & ((uint64_t)1 << eadk_key_home | (uint64_t)1 << eadk_key_on_off);
    np_bundle_game("numplay");
    if (home) break;
    np_wait_release();
    returning = true;
  }
  for (int i = 0; i < np_game_count; i++) free(first_data[i]);
  return np_bundle_end();
}
