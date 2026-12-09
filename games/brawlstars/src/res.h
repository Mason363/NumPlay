#ifndef BS_RES_H
#define BS_RES_H
#include <stdint.h>

typedef struct {
  uint16_t w, h;
  int16_t ox, oy;
  uint8_t ncolors;
  uint8_t flags;
} SprInfo;

typedef struct {
  uint8_t w, h;
  int8_t yoff;
  uint8_t adv;
  uint16_t off;
} BSFontGlyph;

typedef struct {
  uint8_t line_h;
  uint8_t count;
  const uint8_t *tbl;
  const uint8_t *bits;
} BSFont;

extern const uint8_t bs_data_bin[];
extern const uint8_t bs_data_bin_end[];

uint16_t res_u16(const uint8_t *p);
uint32_t res_u32(const uint8_t *p);
int res_spr_count(void);
void res_spr_info(int idx, SprInfo *out);
const uint8_t *res_spr_pal(int idx);
const uint8_t *res_spr_px(int idx);
void res_font(int fidx, BSFont *out);
void res_glyph(const BSFont *f, char c, BSFontGlyph *out);
#endif
