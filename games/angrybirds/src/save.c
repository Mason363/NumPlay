/* The save (save.h). */
#include <stddef.h>
#include <string.h>
#include "plat.h"
#include "save.h"
#include "../../common/np_lz.h"

#define HEAD 8 /* magic, version, size */
#define FILE_MAX (HEAD + NP_LZ_BOUND(sizeof(Progress)) + 4)
static const char head[] = "# Angry Birds' saves: keep this file\n";
static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
#define COPY_MAX (1 + sizeof head + 2 + sizeof AB_SAVE_NAME + 1 + (FILE_MAX + 2) / 3 * 4 + 2)

/* the scratch memory: the packer's table, the progress read, the file, its copy's text */
typedef struct {
  uint16_t table[NP_LZ_HASH];
  Progress p;
  uint8_t file[FILE_MAX];
  uint8_t copy[COPY_MAX];
} Scratch;
_Static_assert(sizeof(Scratch) <= SAVE_SCRATCH, "the scratch memory holds the packing, the file and its copy");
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

/* the copy: the file in base 64, in a comment line of a script */
static bool copy_write(uint32_t len) {
  const uint8_t *bytes = s->file;
  uint32_t nl = sizeof AB_SAVE_NAME - 1;
  uint8_t *p = s->copy;
  *p++ = 0;   /* (a script's first byte: not imported) */
  memcpy(p, head, sizeof head - 1), p += sizeof head - 1;
  *p++ = '#', *p++ = '>';
  memcpy(p, AB_SAVE_NAME, nl), p += nl;
  *p++ = ':';
  for (uint32_t i = 0; i < len; i += 3, p += 4) {
    uint32_t left = len - i;
    uint32_t v = (uint32_t)bytes[i] << 16 | (left > 1 ? (uint32_t)bytes[i + 1] << 8 : 0) | (left > 2 ? bytes[i + 2] : 0);
    p[0] = (uint8_t)b64[v >> 18 & 63];
    p[1] = (uint8_t)b64[v >> 12 & 63];
    p[2] = left > 1 ? (uint8_t)b64[v >> 6 & 63] : '=';
    p[3] = left > 2 ? (uint8_t)b64[v & 63] : '=';
  }
  *p++ = '\n';
  *p++ = 0; /* (a script's text ends with a zero) */
  return plat_save(AB_COPY_NAME, s->copy, (uint32_t)(p - s->copy));
}

static int b64v(uint8_t c) {
  for (int i = 0; i < 64; i++)
    if ((uint8_t)b64[i] == c) return i;
  return -1;
}

/* the copy's file into s->file: its size, 0 if none */
static uint32_t copy_read(void) {
  uint32_t n, nl = sizeof AB_SAVE_NAME - 1;
  const uint8_t *c = plat_load(AB_COPY_NAME, &n);
  if (!c) return 0;
  for (uint32_t i = 0; i + nl + 3 <= n; i++) {
    if (c[i] != '#' || c[i + 1] != '>' || memcmp(c + i + 2, AB_SAVE_NAME, nl) || c[i + 2 + nl] != ':') continue;
    const uint8_t *l = c + i + 3 + nl;
    uint32_t m = 0, o = 0;
    while (l + m < c + n && l[m] != '\n' && l[m]) m++;
    if (!m || m % 4) return 0;
    for (uint32_t k = 0; k < m; k += 4) {
      int v0 = b64v(l[k]), v1 = b64v(l[k + 1]), v2 = l[k + 2] == '=' ? 0 : b64v(l[k + 2]),
          v3 = l[k + 3] == '=' ? 0 : b64v(l[k + 3]);
      if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) return 0;
      uint32_t w = (uint32_t)(v0 << 18 | v1 << 12 | v2 << 6 | v3), got = l[k + 2] == '=' ? 1 : l[k + 3] == '=' ? 2 : 3;
      if (o + got > FILE_MAX) return 0;
      for (uint32_t j = 0; j < got; j++) s->file[o++] = (uint8_t)(w >> (16 - 8 * j));
    }
    return o;
  }
  return 0;
}

bool save_load(Progress *p) {
  uint32_t n = 0;
  const uint8_t *d = plat_load(AB_SAVE_NAME, &n);
  bool ok = d && parse(d, n);
  if (!ok && (n = copy_read()) && parse(s->file, n)) {
    ok = true;
    plat_save(AB_SAVE_NAME, s->file, n);   /* back where it belongs */
  }
  if (!ok) {
    save_fresh(p);
    return false;
  }
  *p = s->p;
  return true;
}

bool save_write(const Progress *p) {
  uint32_t n = pack(p);
  bool ok = plat_save(AB_SAVE_NAME, s->file, n);
  copy_write(n);
  return ok;
}
