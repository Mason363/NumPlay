#ifndef PAPERIO2_SAVE_H
#define PAPERIO2_SAVE_H

#include <stdbool.h>
#include <stdint.h>

#define PIO2_SAVE_MAGIC 0x50494F32u /* "PIO2" */
#define PIO2_SAVE_VER   1u

typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t best_pct10; /* tenths of a percent, 0..1000 */
  uint32_t victories;
  uint32_t best_kills;
  uint32_t total_kills;
  uint32_t games_played;
  uint8_t  skin_id;
  uint8_t  mode;
  uint16_t pad;
  uint32_t crc;
} SaveData;

void save_defaults(SaveData *s);
bool save_load(SaveData *s);
bool save_store(const SaveData *s);

#endif
