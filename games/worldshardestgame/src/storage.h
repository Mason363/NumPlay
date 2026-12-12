/* The save, whg.sav: a line of a Python script, whg_saves.py (games/common/np_saves.h), the only files installing
 * apps from the NumWorks website keeps. An older version's file of its own is taken in. */
#ifndef WHG_STORAGE_H
#define WHG_STORAGE_H
#define WHG_SAVE_NAME "whg.sav"
#define WHG_COPY_NAME "whg_saves.py"

static bool whg_save_ok(const void *b, uint32_t n) {
  WhgProfile q;
  return whg_decode(&q, b, n);
}

/* true: the save read */
static bool whg_storage_load(WhgProfile *p) {
  uint8_t raw[WHG_SAVE_BYTES];
  return np_save_load(WHG_COPY_NAME, WHG_SAVE_NAME, raw, sizeof raw, whg_save_ok) == WHG_SAVE_BYTES &&
         whg_decode(p, raw, sizeof raw);
}

/* false: no room (what was there stays) */
static bool whg_storage_save(const WhgProfile *p) {
  uint8_t raw[WHG_SAVE_BYTES];
  whg_encode(p, raw);
  return np_save_write(WHG_COPY_NAME, WHG_SAVE_NAME, raw, sizeof raw);
}
#endif
