#ifndef BSTAR_SAVE_H
#define BSTAR_SAVE_H

#include <stdbool.h>
#include <stdint.h>

#define BSTAR_SAVE_MAGIC 0x42535452u /* "BSTR" */
#define BSTAR_SAVE_VER   4u
#define BSTAR_SAVE_NAME  "basketballstars.sav"
#define BSTAR_COPY_NAME  "basketballstars_saves.py"

typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t wins;
  uint32_t losses;
  uint32_t cups;
  uint32_t best_total;
  uint32_t total_pts;
  uint32_t total_dunks;
  uint32_t total_threes;
  uint8_t  fav_team, fav_pick, fav_mm, fav_diff;
  /* the tournament in progress */
  uint8_t  t_active, t_state, t_team, t_player, t_mode, t_diff, t_round, t_pos;
  uint8_t  t_opp, pad[3];
  uint32_t t_scores, t_points;
  uint8_t  rounds[36];
  uint8_t  results[32];
  uint32_t crc;
} SaveData;

void save_defaults(SaveData *s);
bool save_load(SaveData *s);
bool save_store(const SaveData *s);

#endif
