#ifndef BS_SAVE_H
#define BS_SAVE_H
#include <stdbool.h>
#include <stdint.h>
#include "data.h"

#define BS_SAVE_MAGIC 0x53545342u
#define BS_SAVE_VER   2u
#define BS_FLAG_GUIDE 1u /* first-run guide seen */

typedef struct {
  uint32_t magic;
  uint16_t version;
  uint16_t size;
  uint8_t sel_brawler;
  uint8_t sel_mode;
  uint8_t flags;
  uint8_t pad;
  uint32_t unlocked_mask;
  uint16_t trophies[BRAWLER_COUNT];
  uint8_t power[BRAWLER_COUNT];
  uint16_t pp[BRAWLER_COUNT];   /* power points */
  uint32_t coins;
  uint32_t tokens;
  uint32_t total_wins;
  uint32_t total_kos;
  uint32_t boxes_opened;
  uint32_t checksum;
} BSProfile;

void save_defaults(BSProfile *p);
int save_total_trophies(const BSProfile *p);
bool save_read(BSProfile *p);
bool save_write(const BSProfile *p);
bool save_parse(BSProfile *p, const uint8_t *buf, size_t len);
#endif
