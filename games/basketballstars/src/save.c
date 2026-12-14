/* Save persistence: basketballstars.sav as a line of basketballstars_saves.py via np_saves.h. */
#include "save.h"
#include "plat.h"
#include "../../common/np_saves.h"
#include <string.h>

static uint32_t crc32_calc(const uint8_t *p, uint32_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (uint32_t i = 0; i < n; i++) {
    c ^= p[i];
    for (int b = 0; b < 8; b++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

void save_defaults(SaveData *s) {
  memset(s, 0, sizeof(*s));
  s->magic = BSTAR_SAVE_MAGIC;
  s->version = BSTAR_SAVE_VER;
}

static bool valid_save_cb(const void *data, uint32_t n) {
  if (n != sizeof(SaveData)) return false;
  const SaveData *s = (const SaveData *)data;
  if (s->magic != BSTAR_SAVE_MAGIC || s->version != BSTAR_SAVE_VER) return false;
  if (s->fav_team >= 17 || s->t_team > 17 || s->t_state > 4) return false;
  uint32_t c = crc32_calc((const uint8_t *)s, (uint32_t)(sizeof(SaveData) - sizeof(uint32_t)));
  return c == s->crc;
}

bool save_load(SaveData *s) {
  SaveData tmp;
  if (np_save_load(BSTAR_COPY_NAME, BSTAR_SAVE_NAME, &tmp, sizeof(tmp), valid_save_cb) >= 0) {
    *s = tmp;
    return true;
  }
  save_defaults(s);
  return false;
}

bool save_store(const SaveData *in) {
  SaveData s = *in;
  s.magic = BSTAR_SAVE_MAGIC;
  s.version = BSTAR_SAVE_VER;
  s.crc = crc32_calc((const uint8_t *)&s, (uint32_t)(sizeof(SaveData) - sizeof(uint32_t)));
  return np_save_write(BSTAR_COPY_NAME, BSTAR_SAVE_NAME, &s, sizeof(s));
}
