#ifndef SNAKEIO_SAVE_H
#define SNAKEIO_SAVE_H

#include <stdbool.h>
#include <stdint.h>

#define SIO_SAVE_MAGIC 0x534E4B49u /* "SNKI" */
#define SIO_SAVE_VER   1u

typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t best_score;
  uint32_t best_kills;
  uint32_t total_kills;
  uint32_t bosses_slain;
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
