/* Saves: the profile (clashroyale.sav: the deck, trophies and tallies) and the battle as it was when Home quit
 * (crresume.sav, read once on the next start), lines of a Python script, clashroyale_saves.py
 * (games/common/np_saves.h): installing apps from the NumWorks website keeps only Python scripts. */
#include <stddef.h>
#include <string.h>
#ifdef DEBUG_RESUME
#include <stdio.h>
#endif
#include "../../common/np_lz.h"
#include "../../common/np_saves.h"
#include "data.h"
#include "game.h"
#include "plat.h"

#define SAVE_NAME "clashroyale.sav"
#define RESUME_NAME "crresume.sav"
#define COPY_NAME "clashroyale_saves.py"
#define MAGIC 0x31595243u   /* "CRY1" */
#define VERSION 1

typedef struct {
  uint32_t magic;
  uint16_t version, size;
  Profile p;
  uint32_t sum;   /* FNV-1a of what is before it */
} SaveFile;

static uint32_t fnv(const void *d, uint32_t n) {
  const uint8_t *p = d;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

static bool profile_ok(const SaveFile *s) {
  if (s->magic != MAGIC || s->version != VERSION || s->size != sizeof(SaveFile)) return false;
  if (s->sum != fnv(s, offsetof(SaveFile, sum))) return false;
  for (int k = 0; k < 8; k++) {
    if (s->p.deck[k] >= NCARDS) return false;
    for (int j = 0; j < k; j++)
      if (s->p.deck[j] == s->p.deck[k]) return false;
  }
  return s->p.trophies >= 0 && s->p.trophies < 100000;
}

static bool file_ok(const void *d, uint32_t n) { return n == sizeof(SaveFile) && profile_ok(d); }

void save_load(void) {
  static SaveFile s;
  if (np_save_load(COPY_NAME, SAVE_NAME, &s, sizeof s, file_ok) == sizeof s && profile_ok(&s)) g.prof = s.p;
}

void save_write(void) {
  SaveFile s;
  memset(&s, 0, sizeof s);
  s.magic = MAGIC, s.version = VERSION, s.size = sizeof s;
  s.p = g.prof;
  s.sum = fnv(&s, offsetof(SaveFile, sum));
  static SaveFile kept;
  if (np_save_read(COPY_NAME, SAVE_NAME, &kept, sizeof kept) == sizeof kept && !memcmp(&kept, &s, sizeof s)) return;
  np_save_write(COPY_NAME, SAVE_NAME, &s, sizeof s);
}

/* ------------------------------------------------------------------ the battle Home kept */
/* (packed by np_saves.h: its table, 8 KB, on the stack; Home comes from the main loop, little is on it) */
void resume_write(void) {
  bt.magic = 0x31424352u, bt.size = sizeof bt;
  np_save_write(COPY_NAME, RESUME_NAME, &bt, sizeof bt);
}

void resume_clear(void) { np_save_remove(COPY_NAME, RESUME_NAME); }

/* a kept battle that can be played on: every index and number in its range */
static bool battle_valid(const Battle *b) {
  if (b->magic != 0x31424352u || b->size != sizeof *b || b->over || b->arena >= NARENAS) return false;
  if (b->time_ms < 0 || b->time_ms > 600000) return false;
  for (int t = 0; t < 2; t++) {
    const Side *s = &b->side[t];
    if (s->nqueue > 8 || s->elixir < 0 || s->elixir > 10 || s->crowns > 3) return false;
    for (int k = 0; k < 8; k++)
      if (s->deck[k] >= NCARDS || (k < s->nqueue && s->queue[k] >= NCARDS)) return false;
    for (int k = 0; k < 4; k++)
      if (s->hand[k] != NONE && s->hand[k] >= NCARDS) return false;
    int16_t tw[3] = {s->king, s->princess[0], s->princess[1]};
    for (int k = 0; k < 3; k++)
      if (tw[k] >= MAXE) return false;
    if (s->king < 0) return false;
  }
  for (int i = 0; i < MAXE; i++) {
    const Ent *e = &b->e[i];
    if (e->used > 1 || (e->used && (e->type >= NUNITS || e->team > 1 || e->lvl > 15 || e->face > 7 || e->anim > 2))) return false;
    if (e->used && (e->x < -2000 || e->x > ARENA_X + 2000 || e->y < -2000 || e->y > ARENA_Y + 2000)) return false;
    if (e->target >= MAXE) return false;
  }
  for (int i = 0; i < MAXP; i++) {
    const Proj *p = &b->p[i];
    if (p->used > 1 || (p->used && (p->type >= NPROJS || p->team > 1 || p->lvl > 15 || p->target >= MAXE))) return false;
  }
  for (int i = 0; i < MAXA; i++) {
    const Area *a = &b->a[i];
    if (a->used > 1 || (a->used && (a->type >= NAREAS || a->team > 1 || a->lvl > 15 || a->hits > 4))) return false;
  }
  for (int i = 0; i < MAXFX; i++)
    if (b->fx[i].used > 1 || (b->fx[i].used && (b->fx[i].kind > FX_TEXT || b->fx[i].len <= 0))) return false;
  return true;
}

static bool resume_ok(const void *d, uint32_t n) { return n == sizeof(Battle) && battle_valid(d); }

bool resume_load(void) {
  uint32_t len;
  const uint8_t *d = plat_load(RESUME_NAME, &len);
  bool ok = false;
  if (d && len > 8) { /* an older version's file: its sum and size, then packed */
    uint32_t head[2];
    memcpy(head, d, 8);
    /* (straight into the battle: nothing else uses it yet) */
    int32_t un = head[1] == sizeof bt ? np_lz_unpack(d + 8, len - 8, (uint8_t *)&bt, sizeof bt) : -2;
    ok = un == (int32_t)sizeof bt && fnv(&bt, sizeof bt) == head[0] && battle_valid(&bt);
#ifdef DEBUG_RESUME
    printf("resume: size %u/%u unpacked %d fnv %d valid %d\n", head[1], (unsigned)sizeof bt, un, fnv(&bt, sizeof bt) == head[0], battle_valid(&bt));
#endif
  }
  if (!ok) ok = np_save_load(COPY_NAME, RESUME_NAME, &bt, sizeof bt, resume_ok) == sizeof bt && battle_valid(&bt);
  if (!ok) memset(&bt, 0, sizeof bt);
  np_save_remove(COPY_NAME, RESUME_NAME);
  return ok;
}
