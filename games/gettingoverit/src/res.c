#include "res.h"

uint16_t res_u16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
uint32_t res_u32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int res_spr_count(void) { return (int)res_u32(goi_data_bin + 4); }
int res_tile_count(void) { return (int)res_u32(goi_data_bin + 8); }

static const uint8_t *spr_ptr(int idx) {
  int n = res_spr_count();
  if (idx < 0 || idx >= n) idx = 0;
  uint32_t tbl = res_u32(goi_data_bin + 16);
  return goi_data_bin + res_u32(goi_data_bin + tbl + (uint32_t)idx * 4u);
}

void res_spr_info(int idx, SprInfo *out) {
  const uint8_t *p = spr_ptr(idx);
  out->w = res_u16(p);
  out->h = res_u16(p + 2);
  out->ox = (int16_t)res_u16(p + 4);
  out->oy = (int16_t)res_u16(p + 6);
  out->ncolors = p[8];
  out->flags = p[9];
}

const uint8_t *res_spr_pal(int idx) { return spr_ptr(idx) + 10; }
const uint8_t *res_spr_px(int idx) {
  const uint8_t *p = spr_ptr(idx);
  return p + 10 + (uint32_t)p[8] * 2u;
}

int res_grid_tile(int gx, int gy) {
  if (gx < GOI_GRID_X0 || gx >= GOI_GRID_X0 + GOI_GRID_W) return -1;
  if (gy < GOI_GRID_Y0 || gy >= GOI_GRID_Y0 + GOI_GRID_H) return -1;
  uint32_t goff = res_u32(goi_data_bin + 12);
  int idx = (gy - GOI_GRID_Y0) * GOI_GRID_W + (gx - GOI_GRID_X0);
  return (int)(int16_t)res_u16(goi_data_bin + goff + (uint32_t)idx * 2u);
}

const uint8_t *res_tile_ptr(int tid) {
  if (tid < 0 || tid >= res_tile_count()) return (const uint8_t *)0;
  uint32_t tbl = res_u32(goi_data_bin + 20);
  return goi_data_bin + res_u32(goi_data_bin + tbl + (uint32_t)tid * 4u);
}

bool res_solid(int wx, int wy) {
  int gx = wx >= 0 ? (wx / GOI_TILE_W) : ((wx - GOI_TILE_W + 1) / GOI_TILE_W);
  int gy = wy >= 0 ? (wy / GOI_TILE_H) : ((wy - GOI_TILE_H + 1) / GOI_TILE_H);
  /* Base floor only beneath existing base tiles (lx = -1..5), never open air to the right */
  if (wy < 4) return res_grid_tile(gx, 0) >= 0;
  int tid = res_grid_tile(gx, gy);
  if (tid < 0) return false;
  int lx = wx - gx * GOI_TILE_W;
  int ly = wy - gy * GOI_TILE_H;
  int py = (GOI_TILE_H - 1) - ly;
  const uint8_t *mask = res_tile_ptr(tid) + 32; /* skip 16*2 byte palette */
  return (mask[py * GOI_MASK_BPR + (lx >> 3)] & (1u << (lx & 7))) != 0;
}
