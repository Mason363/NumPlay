/* What is drawn over the game's picture: the pause menu, the title's Continue / New game, the keys
 * screen. Text is the original's level select font (8x8: digits, capitals, $ - = >, and a few signs
 * drawn here in its style), at 1x or 2x, on boxes; it goes into each 16-line band of the picture as
 * vdp_render() pushes it, so nothing flickers. */
#include "s1.h"
#include "ui.h"
#include "../../common/np_text.h"

#define NBOX 6
#define NTEXT 28
static struct {
  int16_t x, y, w, h;
  uint16_t c;
} boxes[NBOX];
static struct {
  int16_t x, y;
  uint16_t c;
  uint8_t scale;
  const char *s;
} texts[NTEXT];
static int nbox, ntext;
bool ui_active;

void ui_clear(void) { nbox = ntext = 0, ui_active = false; }
void ui_box(int x, int y, int w, int h, uint16_t c) {
  if (nbox < NBOX) boxes[nbox].x = (int16_t)x, boxes[nbox].y = (int16_t)y, boxes[nbox].w = (int16_t)w,
                   boxes[nbox].h = (int16_t)h, boxes[nbox].c = c, nbox++;
  ui_active = true;
}
void ui_text(int x, int y, uint16_t c, int scale, const char *s) {
  if (ntext < NTEXT) texts[ntext].x = (int16_t)x, texts[ntext].y = (int16_t)y, texts[ntext].c = c,
                     texts[ntext].scale = (uint8_t)scale, texts[ntext].s = s, ntext++;
  ui_active = true;
}
#if NP_TEXT_EXTRA
/* in French or Chinese: an accented capital is the font's own with the accent over it, a Chinese letter the
 * 12-pixel font's (as big as the text at 2x, as is at 1x) */
static int cjk_scale(int scale) { return scale > 1 ? 2 : 1; }
static int letter_w(uint32_t c, int scale) {
  char base, second;
  if (c >= 0x80 && !np_latin(c, &base, &second) && !base && np_xglyph(c)) return np_xadvance(c, cjk_scale(scale));
  return 8 * scale * (c >= 0x80 && second ? 2 : 1);
}
int ui_width(const char *s, int scale) {
  int w = 0;
  while (*s) w += letter_w(np_utf8(&s), scale);
  return w;
}
#else
int ui_width(const char *s, int scale) { return (int)strlen(s) * 8 * scale; }
#endif
void ui_text_centred(int y, uint16_t c, int scale, const char *s) { ui_text((320 - ui_width(s, scale)) / 2, y, c, scale, s); }

/* signs the font lacks, one byte a row (the first pixel the high bit) */
static const struct {
  char ch;
  uint8_t rows[8];
} extra[] = {
  {'.', {0, 0, 0, 0, 0, 0, 0x60, 0x60}},  {',', {0, 0, 0, 0, 0, 0x30, 0x30, 0x60}},
  {':', {0, 0, 0x30, 0x30, 0, 0x60, 0x60, 0}}, {'!', {0, 0x0C, 0x18, 0x18, 0x30, 0x30, 0, 0x60}},
  {'?', {0, 0x3C, 0x66, 0x0C, 0x18, 0x30, 0, 0x30}}, {'/', {0, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0}},
  {'\'', {0, 0x18, 0x18, 0x30, 0, 0, 0, 0}}, {'+', {0, 0, 0x18, 0x18, 0x7E, 0x30, 0x30, 0}},
};

/* the glyph's row r as 8 bits (the first pixel the high bit) */
static uint8_t glyph_row(char ch, int r) {
  int t = -1;
  if (ch >= '0' && ch <= '9') t = ch - '0';
  else if (ch == '$') t = 0xA;
  else if (ch == '-') t = 0xB;
  else if (ch == '=') t = 0xC;
  else if (ch == '>') t = 0xD;
  else if (ch == 'Y' || ch == 'Z') t = 0xF + ch - 'Y';
  else if (ch >= 'A' && ch <= 'X') t = 0x11 + ch - 'A';
  else if (ch >= 'a' && ch <= 'z') return glyph_row((char)(ch - 32), r);
  if (t < 0) {
    for (unsigned i = 0; i < sizeof extra / sizeof extra[0]; i++)
      if (extra[i].ch == ch) return extra[i].rows[r];
    return 0;
  }
  const uint8_t *p = (const uint8_t *)DATA(D_TILES) + ((uint32_t)DATAW(D_ARTS)[ART_Art_Text * 2] + t) * 32 + r * 4;
  uint8_t b = 0;
  for (int i = 0; i < 4; i++) {
    if (p[i] >> 4) b |= (uint8_t)(0x80 >> (i * 2));
    if (p[i] & 15) b |= (uint8_t)(0x40 >> (i * 2));
  }
  return b;
}

/* one letter at x */
static void glyph_band(uint16_t *band, int y0, int x, int y, uint16_t c, int scale, char ch, bool shadow) {
  int h = 8 * scale;
  for (int py = 0; py < h; py++) {
    int sy = y + py;
    if (sy < y0 || sy >= y0 + 16) continue;
    uint8_t bits = glyph_row(ch, py / scale);
    if (!bits) continue;
    uint16_t *row = band + (sy - y0) * 320;
    for (int px = 0; px < 8 * scale; px++) {
      if (!(bits & (0x80 >> (px / scale)))) continue;
      int sx = x + px;
      if (shadow) {
        if (sx + 1 < 320 && sy + 1 < y0 + 16) row[320 + sx + 1] = 0;
        continue;
      }
      if ((unsigned)sx < 320) row[sx] = c;
    }
  }
}

#if NP_TEXT_EXTRA
typedef struct { uint16_t *band; int y0; uint16_t c; bool shadow; } Plot;
static void plot(int x, int y, void *ctx) {
  const Plot *p = ctx;
  if (p->shadow) x++, y++;
  if ((unsigned)x >= 320 || y < p->y0 || y >= p->y0 + 16) return;
  p->band[(y - p->y0) * 320 + x] = p->c;
}
/* an accent over a capital (under it, a cedilla), two rows as thick as the font's strokes: the letters'
 * first two rows are empty */
static void accent(int acc, int x, int y, int scale, Plot *pl) {
  static const uint8_t rows[][2] = {{0, 0}, {0x0C, 0x18}, {0x30, 0x18}, {0x18, 0x66}, {0x66, 0x66}, {0x18, 0x30}};
  if (acc > NP_ACC_CEDIL) {
    np_accent(acc, x + 3 * scale / 2, y - scale, scale, plot, pl);
    return;
  }
  int top = acc == NP_ACC_CEDIL ? y + 8 * scale : y - scale;
  for (int r = 0; r < 2; r++)
    for (int i = 0; i < 8; i++)
      if (rows[acc][r] & (0x80 >> i))
        for (int a = 0; a < scale; a++)
          for (int b = 0; b < scale; b++) plot(x + i * scale + b, top + r * scale + a, pl);
}
static void text_band(uint16_t *band, int y0, int x, int y, uint16_t c, int scale, const char *s, bool shadow) {
  int h = 8 * scale;
  if (y + h + 2 * scale <= y0 || y - 2 * scale >= y0 + 16) return;   /* (accents over, cedillas under) */
  Plot pl = {band, y0, shadow ? 0 : c, shadow};
  while (*s) {
    uint32_t cp = np_utf8(&s);
    char base = (char)cp, second = 0;
    int acc = cp >= 0x80 ? np_latin(cp, &base, &second) : NP_ACC_NONE;
    if (cp >= 0x80 && !base) {
      int k = cjk_scale(scale);
      x += np_xdraw(cp, x, y + (h - 12 * k) / 2, k, plot, &pl);
      continue;
    }
    if (base != ' ') glyph_band(band, y0, x, y, c, scale, base, shadow);
    if (acc) accent(acc, x, y, scale, &pl);
    x += 8 * scale;
    if (second) glyph_band(band, y0, x, y, c, scale, second, shadow), x += 8 * scale;
  }
}
#else
static void text_band(uint16_t *band, int y0, int x, int y, uint16_t c, int scale, const char *s, bool shadow) {
  int h = 8 * scale;
  if (y + h <= y0 || y >= y0 + 16) return;
  for (; *s; s++, x += 8 * scale)
    if (*s != ' ') glyph_band(band, y0, x, y, c, scale, *s, shadow);
}
#endif

/* into the band of the picture's lines y0..y0+15 */
void ui_draw_band(uint16_t *band, int y0) {
  for (int i = 0; i < nbox; i++) {
    int ya = boxes[i].y > y0 ? boxes[i].y : y0, yb = boxes[i].y + boxes[i].h < y0 + 16 ? boxes[i].y + boxes[i].h : y0 + 16;
    for (int y = ya; y < yb; y++)
      for (int x = boxes[i].x; x < boxes[i].x + boxes[i].w; x++)
        if ((unsigned)x < 320) band[(y - y0) * 320 + x] = boxes[i].c;
  }
  for (int i = 0; i < ntext; i++)
    text_band(band, y0, texts[i].x, texts[i].y, 0, texts[i].scale, texts[i].s, true);
  for (int i = 0; i < ntext; i++)
    text_band(band, y0, texts[i].x, texts[i].y, texts[i].c, texts[i].scale, texts[i].s, false);
}
