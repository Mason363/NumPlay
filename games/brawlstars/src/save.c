#include <string.h>
#include "plat.h"
#include "save.h"

static uint32_t fnv1a(const uint8_t *data, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; i++) { h ^= data[i]; h *= 16777619u; }
  return h;
}

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static size_t b64_enc(const uint8_t *in, size_t len, char *out) {
  size_t o = 0;
  for (size_t i = 0; i < len; i += 3) {
    uint32_t v = (uint32_t)in[i] << 16;
    if (i + 1 < len) v |= (uint32_t)in[i + 1] << 8;
    if (i + 2 < len) v |= (uint32_t)in[i + 2];
    out[o++] = B64[(v >> 18) & 63];
    out[o++] = B64[(v >> 12) & 63];
    out[o++] = (i + 1 < len) ? B64[(v >> 6) & 63] : '=';
    out[o++] = (i + 2 < len) ? B64[v & 63] : '=';
  }
  out[o] = 0;
  return o;
}

static int b64_val(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

static size_t b64_dec(const char *in, uint8_t *out, size_t max_out) {
  size_t o = 0;
  uint32_t acc = 0;
  int bits = 0;
  for (; *in && *in != '=' && *in != '"' && *in != '\n'; in++) {
    int v = b64_val(*in);
    if (v < 0) continue;
    acc = (acc << 6) | (uint32_t)v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (o < max_out) out[o++] = (uint8_t)((acc >> bits) & 0xFF);
    }
  }
  return o;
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

bool save_read(BSProfile *p) {
  static uint8_t buf[sizeof(BSProfile) + 8];
  size_t len = 0;
  if (plat_storage_read("brawlstars.sav", buf, sizeof buf, &len) && save_parse(p, buf, len)) return true;
  static char py[512];
  len = 0;
  if (plat_storage_read("brawlstars_saves.py", py, sizeof py - 1, &len) && len > 10) {
    py[len] = 0;
    for (size_t i = 0; i < len; i++) if (!py[i]) py[i] = ' '; /* the script's leading and trailing zeros */
    const char *q = strstr(py, "#>brawlstars.sav:");
    if (q) {
      size_t n = b64_dec(q + 17, buf, sizeof buf);
      if (save_parse(p, buf, n)) return true;
    }
  }
  save_defaults(p);
  return false;
}

bool save_write(const BSProfile *in) {
  BSProfile p = *in;
  p.magic = BS_SAVE_MAGIC;
  p.version = BS_SAVE_VER;
  p.size = (uint16_t)sizeof(BSProfile);
  p.checksum = fnv1a((const uint8_t *)&p, sizeof(BSProfile) - sizeof(uint32_t));
  bool ok = plat_storage_write("brawlstars.sav", &p, sizeof p);
  /* the copy NumPlay Studio's Saves reads: a script whose comment holds the save, between the zeros Epsilon wants */
  static char py[512];
  static const char hdr[] = "# Brawl Stars saves: keep this file\n#>brawlstars.sav:";
  py[0] = 0;
  memcpy(py + 1, hdr, sizeof hdr - 1);
  size_t hlen = 1 + sizeof hdr - 1;
  size_t blen = b64_enc((const uint8_t *)&p, sizeof p, py + hlen);
  py[hlen + blen] = '\n';
  py[hlen + blen + 1] = 0;
  plat_storage_write("brawlstars_saves.py", py, hlen + blen + 2);
  return ok;
}
