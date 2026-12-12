/* The save (save.h): a packed file with a magic, a version, its size and a checksum; anything else (a file from
 * another version, damaged, cut short) is not read: a fresh start. */
#include <string.h>
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

uint32_t jj_sum(const void *data, uint32_t n) {
  const uint8_t *p = data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool jj_file_ok(const jj_file *f) {
  if (f->magic != JJ_MAGIC || f->version != JJ_VERSION || f->size != sizeof *f) return false;
  if (f->sum != jj_sum(f, offsetof(jj_file, sum))) return false;
  const jj_profile *p = &f->p;
  if (p->guide_seen > 1 || p->head_start > 1 || p->double_coins > 1 || p->has_run > 1) return false;
  return !p->has_run || jj_valid(&f->run);
}

_Static_assert(offsetof(jj_file, run) == JJ_V1_RUN && offsetof(jj_run, dist) == 40 && offsetof(jj_run, coins) == 44,
               "the first fields stay where version 1 had them");

bool jj_file_v1(const uint8_t *d, uint32_t n, jj_profile *p) {
  uint32_t magic, sum, dist, coins;
  uint16_t version, size;
  if (n != JJ_V1_SIZE) return false;
  memcpy(&magic, d, 4), memcpy(&version, d + 4, 2), memcpy(&size, d + 6, 2), memcpy(&sum, d + JJ_V1_SIZE - 4, 4);
  if (magic != JJ_MAGIC || version != 1 || size != JJ_V1_SIZE || sum != jj_sum(d, JJ_V1_SIZE - 4)) return false;
  memcpy(p, d + offsetof(jj_file, p), sizeof *p);
  if (p->guide_seen > 1 || p->head_start > 1 || p->double_coins > 1 || p->has_run > 1) return false;
  if (p->has_run) {
    memcpy(&dist, d + JJ_V1_RUN + offsetof(jj_run, dist), 4), memcpy(&coins, d + JJ_V1_RUN + offsetof(jj_run, coins), 4);
    uint32_t m = dist / (16 * 18);   /* (DISTANCE_DIVISOR) */
    if (coins < 100000000u && p->coins < 0xffffffffu - coins) p->coins += coins;
    if (m < 10000000u && m > p->best) p->best = m;
    p->has_run = 0;
  }
  return true;
}

static jj_file file;   /* (static: the stack stays small) */

_Static_assert(sizeof(jj_file) != JJ_V1_SIZE, "the versions told apart by their size");
static jj_profile v1;   /* (a version 1 file's records) */
static bool file_ok(const void *d, uint32_t n) {
  if (n != sizeof file) return jj_file_v1(d, n, &v1);
  memcpy(&file, d, sizeof file);
  return jj_file_ok(&file);
}

void save_load(jj_profile *p, jj_run *r) {
  static uint8_t buf[sizeof file > JJ_V1_SIZE ? sizeof file : JJ_V1_SIZE];
  int32_t n = np_save_load(JJ_COPY_NAME, JJ_SAVE_NAME, buf, sizeof buf, file_ok);
  if (n == (int32_t)sizeof file) {
    *p = file.p;
    if (p->has_run) *r = file.run;
  } else if (n == JJ_V1_SIZE) {   /* an older version's: its records go on in a new file */
    *p = v1;
    save_write(p, 0);
  } else {
    memset(p, 0, sizeof *p);
  }
}

bool save_write(const jj_profile *p, const jj_run *r) {
  memset(&file, 0, sizeof file);
  file.magic = JJ_MAGIC, file.version = JJ_VERSION, file.size = sizeof file;
  file.p = *p;
  file.p.has_run = r != 0;
  if (r) file.run = *r;
  file.sum = jj_sum(&file, offsetof(jj_file, sum));
  return np_save_write(JJ_COPY_NAME, JJ_SAVE_NAME, &file, sizeof file);
}
