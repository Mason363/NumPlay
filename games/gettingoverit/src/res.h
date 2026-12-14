#ifndef GOI_RES_H
#define GOI_RES_H
#include <stdbool.h>
#include <stdint.h>
#include "data.h"

typedef struct {
  uint16_t w, h;
  int16_t ox, oy;
  uint8_t ncolors;
  uint8_t flags;
} SprInfo;

extern const uint8_t goi_data_bin[];

uint16_t res_u16(const uint8_t *p);
uint32_t res_u32(const uint8_t *p);
int res_spr_count(void);
int res_tile_count(void);
void res_spr_info(int idx, SprInfo *out);
const uint8_t *res_spr_pal(int idx);
const uint8_t *res_spr_px(int idx);
int res_grid_tile(int gx, int gy);
const uint8_t *res_tile_ptr(int tid);
bool res_solid(int wx, int wy);
#endif
