#ifndef SLITHER_SAVE_H
#define SLITHER_SAVE_H

#include <stdbool.h>
#include <stdint.h>

#define SLTH_SAVE_MAGIC 0x534C5448u /* "SLTH" */
#define SLTH_SAVE_VER   1u

typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t best_length;
  uint32_t best_rank;
  uint32_t total_kills;
  uint32_t games_played;
  uint8_t  skin_id;
  uint8_t  cos_id;
  uint16_t pad;
  uint32_t crc;
} SaveData;

void save_defaults(SaveData *s);
bool save_load(SaveData *s);
bool save_store(const SaveData *s);

#endif
