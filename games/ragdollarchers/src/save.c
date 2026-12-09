/* Save persistence (ragdollarchers.sav + base64 backup in ragdollarchers_saves.py). */
#include <stddef.h>
#include <string.h>
#include "plat.h"
#include "save.h"

static uint8_t *scratch;
void save_scratch(void *mem) { scratch = (uint8_t *)mem; }

void save_fresh(Progress *p) {
  memset(p, 0, sizeof *p);
  p->equipped[0] = 0;
  p->equipped[1] = 0;
  p->equipped[2] = 0;
  p->blood_color = BLOOD_RED;
  p->pvp_cpu = 1;
  p->coop_ai = 1;
}

uint32_t save_sum(const void *data, uint32_t n) {
  const uint8_t *p = (const uint8_t *)data;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
  return h;
}

bool save_ok(const SaveFile *f) {
  if (f->magic != RA_MAGIC || (f->version != RA_VERSION && f->version != 1) || f->size != sizeof *f) return false;
  if (f->sum != save_sum(f, offsetof(SaveFile, sum))) return false;
  const Progress *p = &f->p;
  if (p->up_health > 8 || p->up_stamina > 8 || p->up_stam_ref > 8 || p->up_damage > 8 || p->up_pull > 8)
    return false;
  if (p->up_armor > 6 || p->up_lives > 2 || p->up_slots > 2) return false;
  for (int i = 0; i < 3; i++)
    if (p->equipped[i] >= 33) return false;
  if (p->blood_color >= (f->version == 1 ? 4 : BLOOD_COUNT) || p->pvp_mode >= 5) return false;
  if (p->pvp_cpu > 1 || p->coop_ai > 1 || p->guide_seen > 1) return false;
  return true;
}

static const char head[] = "# Ragdoll Archers saves: keep this file\n";
static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
#define COPY_BYTES (1 + sizeof head + 2 + sizeof RA_SAVE_NAME + 1 + (sizeof(SaveFile) + 2) / 3 * 4 + 2)

_Static_assert(sizeof(SaveFile) + COPY_BYTES <= SAVE_SCRATCH, "scratch fits SaveFile and backup");

static bool copy_write(const SaveFile *f) {
  uint8_t *copy = scratch + sizeof(SaveFile);
  const uint8_t *bytes = (const uint8_t *)f;
  uint32_t len = sizeof *f, nl = sizeof RA_SAVE_NAME - 1;
  uint8_t *p = copy;
  *p++ = 0;
  memcpy(p, head, sizeof head - 1);
  p += sizeof head - 1;
  *p++ = '#';
  *p++ = '>';
  memcpy(p, RA_SAVE_NAME, nl);
  p += nl;
  *p++ = ':';
  for (uint32_t i = 0; i < len; i += 3, p += 4) {
    uint32_t left = len - i;
    uint32_t v = ((uint32_t)bytes[i] << 16) | (left > 1 ? ((uint32_t)bytes[i + 1] << 8) : 0) |
                 (left > 2 ? bytes[i + 2] : 0);
    p[0] = (uint8_t)b64[(v >> 18) & 63];
    p[1] = (uint8_t)b64[(v >> 12) & 63];
    p[2] = left > 1 ? (uint8_t)b64[(v >> 6) & 63] : '=';
    p[3] = left > 2 ? (uint8_t)b64[v & 63] : '=';
  }
  *p++ = '\n';
  *p++ = 0;
  return plat_save(RA_COPY_NAME, copy, (uint32_t)(p - copy));
}

static int b64v(uint8_t c) {
  for (int i = 0; i < 64; i++)
    if ((uint8_t)b64[i] == c) return i;
  return -1;
}

static bool copy_read(SaveFile *f) {
  uint32_t n, nl = sizeof RA_SAVE_NAME - 1;
  const uint8_t *c = plat_load(RA_COPY_NAME, &n);
  if (!c) return false;
  for (uint32_t i = 0; i + nl + 3 <= n; i++) {
    if (c[i] != '#' || c[i + 1] != '>' || memcmp(c + i + 2, RA_SAVE_NAME, nl) || c[i + 2 + nl] != ':') continue;
    const uint8_t *l = c + i + 3 + nl;
    uint32_t m = 0;
    while (l + m < c + n && l[m] != '\n' && l[m]) m++;
    if (m != (sizeof *f + 2) / 3 * 4) return false;
    uint8_t *bytes = (uint8_t *)f;
    uint32_t o = 0;
    for (uint32_t k = 0; k < m; k += 4) {
      int v0 = b64v(l[k]), v1 = b64v(l[k + 1]);
      int v2 = l[k + 2] == '=' ? 0 : b64v(l[k + 2]);
      int v3 = l[k + 3] == '=' ? 0 : b64v(l[k + 3]);
      if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) return false;
      uint32_t w = (uint32_t)((v0 << 18) | (v1 << 12) | (v2 << 6) | v3);
      if (o < sizeof *f) bytes[o++] = (uint8_t)(w >> 16);
      if (o < sizeof *f) bytes[o++] = (uint8_t)(w >> 8);
      if (o < sizeof *f) bytes[o++] = (uint8_t)w;
    }
    return true;
  }
  return false;
}

bool save_load(Progress *p) {
  SaveFile *file = (SaveFile *)scratch;
  uint32_t n;
  const uint8_t *d = plat_load(RA_SAVE_NAME, &n);
  bool ok = false;
  if (d && n == sizeof *file) {
    memcpy(file, d, sizeof *file);
    ok = save_ok(file);
  }
  if (!ok && copy_read(file) && save_ok(file)) {
    ok = true;
    plat_save(RA_SAVE_NAME, file, sizeof *file);
  }
  if (!ok) {
    save_fresh(p);
    return false;
  }
  *p = file->p;
  if (file->version == 1) {
    /* Version 1 had red, green, blue, none */
    static const uint8_t V1_BLOOD[4] = { BLOOD_RED, BLOOD_GREEN, BLOOD_BLUE, BLOOD_RED };
    p->off = p->blood_color == 3 ? SET_BLOOD : 0;
    p->blood_color = V1_BLOOD[p->blood_color];
    p->two_coop = 0;
  }
  return true;
}

bool save_write(const Progress *p) {
  SaveFile *file = (SaveFile *)scratch;
  memset(file, 0, sizeof *file);
  file->magic = RA_MAGIC;
  file->version = RA_VERSION;
  file->size = sizeof *file;
  file->p = *p;
  file->sum = save_sum(file, offsetof(SaveFile, sum));
  bool ok = plat_save(RA_SAVE_NAME, file, sizeof *file);
  copy_write(file);
  return ok;
}
