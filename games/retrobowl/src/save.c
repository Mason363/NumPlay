/* Save persistence: retrobowl.sav as a line of retrobowl_saves.py via games/common/np_saves.h. */
#include <stddef.h>
#include <string.h>
#include "data.h"
#include "plat.h"
#include "save.h"
#include "../../common/np_saves.h"

typedef struct {
  uint32_t magic;
  uint16_t version, size;
  Career c;
  uint32_t sum;
} SaveFile;

static uint8_t *scratch;
void save_scratch(void *mem) { scratch = (uint8_t *)mem; }

uint32_t save_sum(const void *data, uint32_t n) {
  const uint8_t *p = (const uint8_t *)data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

static bool sane(const Career *c) {
  if (c->team >= TEAM_COUNT || c->week < 1 || c->week > 23 || c->diff > 4 || c->qtr < 1 || c->qtr > 3) return false;
  if (c->nroster > ROSTER_MAX || c->nfa > FA_MAX || c->ndraft > DRAFT_MAX || c->sched_year >= SCHED_YEARS) return false;
  for (int i = 0; i < 3; i++)
    if (c->fac[i] < 1 || c->fac[i] > 5) return false;
  for (int i = 0; i < c->nroster; i++)
    if (c->roster[i].pos >= POS_COUNT) return false;
  return c->has == 1;
}

static bool file_ok(const void *data, uint32_t n) {
  if (n != sizeof(SaveFile)) return false;
  const SaveFile *f = (const SaveFile *)data;
  return f->magic == RB_MAGIC && f->version == RB_VERSION && f->size == sizeof *f &&
         f->sum == save_sum(f, offsetof(SaveFile, sum)) && sane(&f->c);
}

_Static_assert(sizeof(SaveFile) <= SAVE_SCRATCH, "scratch fits SaveFile");

bool save_load(Career *c) {
  SaveFile *f = (SaveFile *)scratch;
  if (np_save_load(RB_COPY_NAME, RB_SAVE_NAME, f, sizeof *f, file_ok) < 0) {
    memset(c, 0, sizeof *c);
    return false;
  }
  *c = f->c;
  return true;
}

bool save_write(const Career *c) {
  if (!c->has) return false;
  SaveFile *f = (SaveFile *)scratch;
  memset(f, 0, sizeof *f);
  f->magic = RB_MAGIC;
  f->version = RB_VERSION;
  f->size = sizeof *f;
  f->c = *c;
  f->sum = save_sum(f, offsetof(SaveFile, sum));
  return np_save_write(RB_COPY_NAME, RB_SAVE_NAME, f, sizeof *f);
}
