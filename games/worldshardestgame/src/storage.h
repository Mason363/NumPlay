/* The save, whg.sav, and its copy in a Python script, whg_saves.py ("#>whg.sav:<base64>"): installing apps from
 * the NumWorks website keeps only scripts, so the save comes back from the copy. */
#ifndef WHG_STORAGE_H
#define WHG_STORAGE_H
#define WHG_SAVE_NAME "whg.sav"
#define WHG_COPY_NAME "whg_saves.py"

static const char whg_copy_head[] = "# The World's Hardest Game's saves: keep this file\n#>" WHG_SAVE_NAME ":";
static const char whg_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int whg_b64_value(uint8_t c) {
  for (int i = 0; i < 64; i++)
    if ((uint8_t)whg_b64[i] == c) return i;
  return -1;
}

/* the copy's line back into raw bytes; false if it isn't one whole save */
static bool whg_copy_read(uint8_t raw[WHG_SAVE_BYTES]) {
  uint32_t n = 0;
  const uint8_t *c = ef_read(WHG_COPY_NAME, &n);
  static const char mark[] = "#>" WHG_SAVE_NAME ":";
  const uint8_t *l = NULL;
  for (uint32_t i = 0; c && i + sizeof mark - 1 <= n && !l; i++)
    if (!memcmp(c + i, mark, sizeof mark - 1)) l = c + i + sizeof mark - 1;
  if (!l) return false;
  enum { LEN = (WHG_SAVE_BYTES + 2) / 3 * 4 };
  if (l + LEN > c + n) return false;
  unsigned o = 0;
  for (unsigned i = 0; i < LEN; i += 4) {
    int pad = l[i + 3] != '=' ? 0 : l[i + 2] != '=' ? 1 : 2;
    int v[4];
    for (int k = 0; k < 4; k++) v[k] = k >= 4 - pad ? 0 : whg_b64_value(l[i + k]);
    if (v[0] < 0 || v[1] < 0 || v[2] < 0 || v[3] < 0) return false;
    uint32_t w = (uint32_t)v[0] << 18 | (uint32_t)v[1] << 12 | (uint32_t)v[2] << 6 | (uint32_t)v[3];
    for (int k = 0; k < 3 - pad; k++) {
      if (o >= WHG_SAVE_BYTES) return false;
      raw[o++] = (uint8_t)(w >> (16 - 8 * k));
    }
  }
  return o == WHG_SAVE_BYTES;
}

/* 1: from the save, 2: from the copy (to be written again), 0: neither */
static int whg_storage_load(WhgProfile *p) {
  uint32_t size = 0;
  const uint8_t *b = ef_read(WHG_SAVE_NAME, &size);
  if (whg_decode(p, b, size)) return 1;
  uint8_t raw[WHG_SAVE_BYTES];
  return whg_copy_read(raw) && whg_decode(p, raw, sizeof raw) ? 2 : 0;
}

static bool whg_storage_save(const WhgProfile *p) {
  uint8_t raw[WHG_SAVE_BYTES];
  whg_encode(p, raw);
  if (!ef_write(WHG_SAVE_NAME, raw, sizeof raw)) return false;
  /* a script: its status byte, its text, a zero */
  uint8_t o[1 + sizeof whg_copy_head - 1 + (WHG_SAVE_BYTES + 2) / 3 * 4 + 2], *q = o;
  *q++ = 0;
  memcpy(q, whg_copy_head, sizeof whg_copy_head - 1);
  q += sizeof whg_copy_head - 1;
  for (unsigned i = 0; i < WHG_SAVE_BYTES; i += 3, q += 4) {
    unsigned left = WHG_SAVE_BYTES - i;
    uint32_t v = (uint32_t)raw[i] << 16 | (left > 1 ? (uint32_t)raw[i + 1] << 8 : 0) | (left > 2 ? raw[i + 2] : 0);
    q[0] = (uint8_t)whg_b64[v >> 18 & 63];
    q[1] = (uint8_t)whg_b64[v >> 12 & 63];
    q[2] = left > 1 ? (uint8_t)whg_b64[v >> 6 & 63] : '=';
    q[3] = left > 2 ? (uint8_t)whg_b64[v & 63] : '=';
  }
  *q++ = '\n';
  *q++ = 0;
  ef_write(WHG_COPY_NAME, o, (uint32_t)(q - o)); /* (the save itself is written: a full storage loses only the copy) */
  return true;
}
#endif
