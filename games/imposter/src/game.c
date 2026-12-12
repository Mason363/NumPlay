/* Imposter: the players, the settings, the rounds and the save. */
#include "game.h"
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"

save_t sv;
const uint8_t timer_minutes[N_TIMERS] = {0, 1, 2, 3, 5};

#define SAVE_NAME "imposter.sav"
#define COPY_NAME "imposter_saves.py"
#define VERSION 1
#define ALL_CATS (((uint32_t)1 << N_CATS) - 1)

/* ---- chance */
static uint32_t seed = 1;
void rnd_seed(uint32_t s) { seed = s ? s : 0x9E3779B9u; }
/* the moment a key is pressed adds to the chance */
void rnd_stir(uint32_t v) {
  seed ^= v * 2654435761u;
  if (!seed) seed = 1;
  rnd();
}
uint32_t rnd(void) {
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return seed;
}
static int rnd_below(int n) { return (int)(rnd() % (uint32_t)n); }

/* ---- the rules */
int max_imposters(int players) { return players >= 7 ? 3 : players >= 5 ? 2 : 1; }
int imposters_now(void) {
  int m = max_imposters(sv.nplayers);
  return sv.imposters < m ? sv.imposters : m;
}
bool cat_on(int c) { return !sv.cats || (sv.cats >> c & 1); }
int cats_chosen(void) {
  int n = 0;
  for (int c = 0; c < N_CATS; c++) n += cat_on(c);
  return n;
}
bool is_imposter(int p) { return sv.imps >> p & 1; }

static bool used(int c, int i) { return sv.used[c * 8 + i / 8] >> (i % 8) & 1; }
static void use(int c, int i) { sv.used[c * 8 + i / 8] |= (uint8_t)(1 << (i % 8)); }
static int unused_count(int c) {
  int n = 0, k = word_count(c);
  for (int i = 0; i < k; i++) n += !used(c, i);
  return n;
}

int word_text(uint16_t w, char *out) {
  int c = w >> 6;
  if (w == NO_WORD || c >= N_CATS) return out[0] = 0, 0;
  word_get(c, w & 63, out, WORD_MAX + 1);
  return c;
}

/* a word of the chosen categories not played yet, every one as likely; a category played through starts again
 * (but not with the word just played) */
static uint16_t pick_word(void) {
  int total = 0;
  for (int c = 0; c < N_CATS; c++) {
    if (!cat_on(c)) continue;
    if (!unused_count(c)) memset(sv.used + c * 8, 0, 8);
    total += unused_count(c);
  }
  uint16_t skip = NO_WORD;
  if (sv.last != NO_WORD && cat_on(sv.last >> 6) && !used(sv.last >> 6, sv.last & 63) && total > 1) skip = sv.last, total--;
  int r = rnd_below(total);
  for (int c = 0; c < N_CATS; c++) {
    if (!cat_on(c)) continue;
    for (int i = 0, k = word_count(c); i < k; i++)
      if (!used(c, i) && (uint16_t)(c << 6 | i) != skip && r-- == 0) {
        use(c, i);
        return (uint16_t)(c << 6 | i);
      }
  }
  return 0; /* (never) */
}

void round_new(void) {
  int n = sv.nplayers, k = imposters_now();
  sv.word = pick_word();
  sv.last = sv.word;
  sv.imps = 0;
  while (k) {
    int p = rnd_below(n);
    if (!is_imposter(p)) sv.imps |= (uint16_t)(1 << p), k--;
  }
  sv.starter = (uint8_t)rnd_below(n);
  sv.turn = 0;
  sv.phase = PH_PASS;
  sv.time_left = (uint32_t)timer_minutes[sv.timer] * 60000;
  if (sv.rounds < 0xFFFF) sv.rounds++;
  game_save();
}

void round_end(void) {
  sv.phase = PH_NONE;
  game_save();
}

/* ---- the save, a line of a Python script (games/common/np_saves.h): installing apps from the NumWorks website
 * keeps only scripts */
void game_defaults(void) {
  memset(&sv, 0, sizeof sv);
  sv.imposters = 1, sv.hint = 1;
  sv.word = sv.last = NO_WORD;
}

static bool name_ok(const char *s) {
  int n = 0;
  while (n <= NAME_MAX && s[n]) {
    char ch = s[n];
    if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == ' ')) return false;
    n++;
  }
  return n >= 1 && n <= NAME_MAX && s[0] != ' ' && s[n - 1] != ' ';
}

static bool word_ok(uint16_t w) { return w >> 6 < N_CATS && (int)(w & 63) < word_count(w >> 6); }

static bool usable(const void *d, uint32_t n) {
  const save_t *s = d;
  return n == sizeof *s && !memcmp(s->magic, "IMPS", 4) && s->version == VERSION;
}

/* whatever the file held: a save this game could have written */
static void sanitize(void) {
  int n = 0;
  int count = sv.nplayers <= MAX_PLAYERS ? sv.nplayers : MAX_PLAYERS;
  bool same = true;
  for (int i = 0; i < count; i++) {
    sv.names[i][NAME_MAX] = 0;
    if (name_ok(sv.names[i])) {
      if (n != i) memcpy(sv.names[n], sv.names[i], NAME_MAX + 1);
      n++;
    } else {
      same = false;
    }
  }
  for (int i = n; i < MAX_PLAYERS; i++) memset(sv.names[i], 0, NAME_MAX + 1);
  sv.nplayers = (uint8_t)n;
  if (sv.imposters < 1 || sv.imposters > 3) sv.imposters = 1;
  if (sv.hint > 1) sv.hint = 1;
  if (sv.timer >= N_TIMERS) sv.timer = 0;
  sv.cats &= ALL_CATS;
  if (sv.cats == ALL_CATS) sv.cats = 0;
  if (sv.last != NO_WORD && !word_ok(sv.last)) sv.last = NO_WORD;
  sv.flags &= 1;
  /* a round in progress, if it still stands */
  int k = 0;
  for (int i = 0; i < MAX_PLAYERS; i++) k += sv.imps >> i & 1;
  if (sv.phase > PH_REVEAL || !same || n < MIN_PLAYERS || !word_ok(sv.word) || sv.imps >> n || k < 1 ||
      k > max_imposters(n) || sv.turn >= n || sv.starter >= n || sv.time_left > 5 * 60000u)
    sv.phase = PH_NONE;
  if (sv.phase == PH_NONE) sv.word = NO_WORD, sv.imps = 0, sv.turn = sv.starter = 0, sv.time_left = 0;
}

void game_load(void) {
  static save_t s;
  if (np_save_load(COPY_NAME, SAVE_NAME, &s, sizeof s, usable) == sizeof s && usable(&s, sizeof s)) {
    sv = s;
    sanitize();
    return;
  }
  game_defaults();
}

void game_save(void) {
  memcpy(sv.magic, "IMPS", 4);
  sv.version = VERSION;
  np_save_write(COPY_NAME, SAVE_NAME, &sv, sizeof sv);
}
