/* The save (save.h). */
#include <stddef.h>
#include <string.h>
#include "save.h"
#include "../../common/np_lz.h"
#include "../../common/np_saves.h"

#define HEAD 8 /* magic, version, size */
#define FILE_MAX (HEAD + NP_LZ_BOUND(sizeof(Progress)) + 4)

/* the scratch memory: the packer's table, the progress read, the file */
typedef struct {
  uint16_t table[NP_LZ_HASH];
  Progress p;
  uint8_t file[FILE_MAX];
} Scratch;
_Static_assert(sizeof(Scratch) <= SAVE_SCRATCH, "the scratch memory holds the packing and the file");
_Static_assert(sizeof(SaveFile) <= FILE_MAX, "a version 1 file is read there too");
static Scratch *s;
void save_scratch(void *mem) { s = mem; }

void save_fresh(Progress *p) {
  memset(p, 0, sizeof *p);
}

uint32_t save_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

static bool progress_ok(const Progress *p) {
  for (int i = 0; i < LEVEL_COUNT; i++)
    if (p->stars[i] > 3 || p->eagle[i] > 100 || p->flags[i] > 7) return false;
  return p->last < LEVEL_COUNT && p->guide <= 1 && p->eagle_lock_on <= 1 && p->eagle_level < LEVEL_COUNT;
}

/* a file (n bytes, unaligned) read into s->p; false if it isn't a good one */
static bool parse(const uint8_t *f, uint32_t n) {
  uint32_t magic, sum;
  uint16_t version, size;
  if (n < HEAD + 4) return false;
  memcpy(&magic, f, 4), memcpy(&version, f + 4, 2), memcpy(&size, f + 6, 2), memcpy(&sum, f + n - 4, 4);
  if (magic != AB_MAGIC || size != n || sum != save_sum(f, n - 4)) return false;
  if (version == 1) {
    if (n != sizeof(SaveFile)) return false;
    memcpy(&s->p, f + offsetof(SaveFile, p), sizeof s->p);
  } else if (version != AB_VERSION || np_lz_unpack(f + HEAD, n - HEAD - 4, (uint8_t *)&s->p, sizeof s->p) != sizeof s->p)
    return false;
  return progress_ok(&s->p);
}

/* p's file in s->file; its size */
static uint32_t pack(const Progress *p) {
  uint32_t magic = AB_MAGIC, n = HEAD + np_lz_pack((const uint8_t *)p, sizeof *p, s->file + HEAD, s->table) + 4, sum;
  uint16_t version = AB_VERSION, size = (uint16_t)n;
  memcpy(s->file, &magic, 4), memcpy(s->file + 4, &version, 2), memcpy(s->file + 6, &size, 2);
  sum = save_sum(s->file, n - 4);
  memcpy(s->file + n - 4, &sum, 4);
  return n;
}

static bool file_ok(const void *f, uint32_t n) { return parse(f, n); }

bool save_load(Progress *p) {
  if (np_save_load(AB_COPY_NAME, AB_SAVE_NAME, s->file, FILE_MAX, file_ok) < 0) {
    save_fresh(p);
    return false;
  }
  *p = s->p;
  return true;
}

bool save_write(const Progress *p) {
  uint32_t n = pack(p);
  return np_save_write(AB_COPY_NAME, AB_SAVE_NAME, s->file, n);
}
