#ifndef SNAKEIO_RES_H
#define SNAKEIO_RES_H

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
void res_blit_band_glow(uint16_t *band, int by, int bh, int spr_id, int x, int y, uint16_t tint_add);
void res_blit_band_scaled(uint16_t *band, int by, int bh, int spr_id, int cx, int cy, int scale_q8, bool glow);
void res_tile_bg_band(uint16_t *band, int by, int bh, int cam_x, int cam_y);

#endif
