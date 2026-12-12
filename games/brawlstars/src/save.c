#include <string.h>
#include "plat.h"
#include "save.h"
#include "../../common/np_saves.h"

/* the save: a line of a Python script (games/common/np_saves.h), the only files the NumWorks website keeps */
#define SAVE_NAME "brawlstars.sav"
#define COPY_NAME "brawlstars_saves.py"

static uint32_t fnv1a(const uint8_t *data, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; i++) { h ^= data[i]; h *= 16777619u; }
  return h;
}

void save_defaults(BSProfile *p) {
  memset(p, 0, sizeof *p);
  p->magic = BS_SAVE_MAGIC;
  p->version = BS_SAVE_VER;
  p->size = (uint16_t)sizeof(BSProfile);
  p->sel_mode = MODE_GEMGRAB;
  p->unlocked_mask = 1u; /* Shelly, as in the original */
  for (int i = 0; i < BRAWLER_COUNT; i++) p->power[i] = 1;
}

int save_total_trophies(const BSProfile *p) {
  int t = 0;
  for (int i = 0; i < BRAWLER_COUNT; i++) t += p->trophies[i];
  return t;
}

/* Version 1 layout, read once and moved to version 2. */
typedef struct {
  uint32_t magic;
  uint16_t version, size;
  uint8_t sel_brawler, sel_mode, box_tokens, pad;
  uint32_t unlocked_mask;
  uint16_t trophies[BRAWLER_COUNT];
  uint8_t power[BRAWLER_COUNT];
  uint32_t coins, total_wins, total_kos, boxes_opened, checksum;
} BSProfileV1;

static void sanitize(BSProfile *p) {
  if (p->sel_brawler >= BRAWLER_COUNT) p->sel_brawler = 0;
  if (p->sel_mode >= MODE_COUNT) p->sel_mode = 0;
  p->unlocked_mask = (p->unlocked_mask & ((1u << BRAWLER_COUNT) - 1)) | 1u;
  if (!(p->unlocked_mask & (1u << p->sel_brawler))) p->sel_brawler = 0;
  for (int i = 0; i < BRAWLER_COUNT; i++) {
    if (p->power[i] < 1) p->power[i] = 1;
    if (p->power[i] > 9) p->power[i] = 9;
    if (p->pp[i] > 9999) p->pp[i] = 9999;
  }
}

bool save_parse(BSProfile *p, const uint8_t *buf, size_t len) {
  if (len == sizeof(BSProfile)) {
    BSProfile t;
    memcpy(&t, buf, sizeof t);
    if (t.magic == BS_SAVE_MAGIC && t.version == BS_SAVE_VER && t.size == sizeof t &&
        fnv1a((const uint8_t *)&t, sizeof t - 4) == t.checksum) {
      sanitize(&t);
      *p = t;
      return true;
    }
  }
  if (len == sizeof(BSProfileV1)) {
    BSProfileV1 o;
    memcpy(&o, buf, sizeof o);
    if (o.magic == BS_SAVE_MAGIC && o.version == 1 && o.size == sizeof o &&
        fnv1a((const uint8_t *)&o, sizeof o - 4) == o.checksum) {
      save_defaults(p);
      p->sel_brawler = o.sel_brawler;
      p->sel_mode = o.sel_mode;
      p->unlocked_mask = o.unlocked_mask;
      memcpy(p->trophies, o.trophies, sizeof p->trophies);
      memcpy(p->power, o.power, sizeof p->power);
      p->coins = o.coins;
      p->tokens = o.box_tokens;
      p->total_wins = o.total_wins;
      p->total_kos = o.total_kos;
      p->boxes_opened = o.boxes_opened;
      sanitize(p);
      return true;
    }
  }
  return false;
}

static bool file_ok(const void *d, uint32_t n) {
  static BSProfile t;
  return save_parse(&t, d, n);
}

bool save_read(BSProfile *p) {
  static uint8_t buf[sizeof(BSProfile) + 8];
  int32_t n = np_save_load(COPY_NAME, SAVE_NAME, buf, sizeof buf, file_ok);
  if (n >= 0 && save_parse(p, buf, (size_t)n)) return true;
  save_defaults(p);
  return false;
}

bool save_write(const BSProfile *in) {
  BSProfile p = *in;
  p.magic = BS_SAVE_MAGIC;
  p.version = BS_SAVE_VER;
  p.size = (uint16_t)sizeof(BSProfile);
  p.checksum = fnv1a((const uint8_t *)&p, sizeof(BSProfile) - sizeof(uint32_t));
  return np_save_write(COPY_NAME, SAVE_NAME, &p, sizeof p);
}
