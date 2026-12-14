#include <string.h>
#include "plat.h"
#include "save.h"
#include "../../common/np_saves.h"

void save_scratch(void *buf) { (void)buf; }

static uint32_t fnv1a(const uint8_t *d, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; i++) { h ^= d[i]; h *= 16777619u; }
  return h;
}

void save_defaults(GoiSave *s) {
  memset(s, 0, sizeof *s);
  s->magic = GOI_SAVE_MAGIC;
  s->version = GOI_SAVE_VER;
  s->size = (uint16_t)sizeof(GoiSave);
}

static bool valid(const GoiSave *s) {
  if (s->magic != GOI_SAVE_MAGIC || s->version != GOI_SAVE_VER || s->size != sizeof(GoiSave)) return false;
  return fnv1a((const uint8_t *)s, sizeof(GoiSave) - sizeof(uint32_t)) == s->checksum;
}

static bool file_ok(const void *data, uint32_t n) {
  if (n != sizeof(GoiSave)) return false;
  GoiSave t;
  memcpy(&t, data, sizeof t);
  return valid(&t);
}

bool save_load(GoiSave *s) {
  GoiSave tmp;
  if (np_save_load(GOI_COPY_NAME, GOI_SAVE_NAME, &tmp, sizeof tmp, file_ok) >= 0) {
    *s = tmp;
    return true;
  }
  save_defaults(s);
  return false;
}

bool save_write(const GoiSave *in) {
  GoiSave s = *in;
  s.magic = GOI_SAVE_MAGIC;
  s.version = GOI_SAVE_VER;
  s.size = (uint16_t)sizeof(GoiSave);
  s.checksum = fnv1a((const uint8_t *)&s, sizeof(GoiSave) - sizeof(uint32_t));
  return np_save_write(GOI_COPY_NAME, GOI_SAVE_NAME, &s, sizeof s);
}
