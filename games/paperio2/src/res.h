#ifndef PAPERIO2_RES_H
#define PAPERIO2_RES_H

#include <stdbool.h>
#include <stdint.h>
#include "data.h"

typedef struct {
  uint16_t w, h;
  int16_t  ox, oy;
  uint8_t  ncolors;
  uint8_t  flags;
  const uint8_t  *pal;
  const uint8_t  *px;
} Sprite;

bool res_init(void);
bool res_sprite(int id, Sprite *out);
void res_blit_band(uint16_t *band, int by, int bh, int spr_id, int x, int y);

#endif
