/* PICO-8 carts read from their files as tools/p8cart.py reads them, for the same bytes:
 * - a .p8.png: an 8-bit RGB or RGBA PNG of 160 x 205 whose pixels hold a byte each (the low 2 bits of alpha, red,
 *   green, blue): the ROM, then the code, plain or packed in PICO-8's ":c:" format or its "pxa" one (unpacked with
 *   Lexaloffle's algorithms: p8_compress.c, zlib licence; pxa_compress_snippets.c, MIT licence). The label is the
 *   picture's 128 x 128 at (16, 24), each pixel the colour it is (the low 2 bits held data), else the closest.
 * - a .p8: text. Its code's UTF-8 symbols become P8SCII, its __gfx__, __gff__, __map__, __sfx__ and __music__
 *   become memory as femto8's parser does (MIT licence), its __label__ the label. */
#include "cartfile.h"
#include <stdlib.h>
#include <string.h>
#include "inflate.h"

#define LABEL_PX (128 * 128)
#define CODE_AT P8_ROM_SIZE
#define CART_BYTES 0x8000

/* ------------------------------------------------------------ a growing buffer */
typedef struct {
  uint8_t *p;
  uint32_t n, cap;
  bool full; /* (out of memory) */
} buf_t;

static bool grow(buf_t *b, uint32_t more) {
  if (b->full) return false;
  if (b->n + more <= b->cap) return true;
  uint32_t cap = b->cap ? b->cap : 1024;
  while (cap < b->n + more) cap *= 2;
  uint8_t *p = realloc(b->p, cap);
  if (!p) return b->full = true, false;
  b->p = p, b->cap = cap;
  return true;
}
static void put(buf_t *b, uint8_t c) {
  if (grow(b, 1)) b->p[b->n++] = c;
}
static void put_n(buf_t *b, const void *d, uint32_t n) {
  if (n && grow(b, n)) memcpy(b->p + b->n, d, n), b->n += n;
}
/* the code kept (a zero after it: never empty, malloc(0) may give NULL) */
static bool keep_code(buf_t *b, cartfile_t *c) {
  put(b, 0);
  if (b->full) return free(b->p), false;
  c->code = b->p, c->code_len = b->n - 1;
  return true;
}

/* ------------------------------------------------------------ names */
static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }
static bool ends(const char *s, size_t n, const char *end) {
  size_t k = strlen(end);
  if (n < k) return false;
  for (size_t i = 0; i < k; i++)
    if (lower(s[n - k + i]) != end[i]) return false;
  return true;
}
/* (the length of a name without .tns: the TI-Nspire's files end with it) */
static size_t bare(const char *file) {
  size_t n = strlen(file);
  return ends(file, n, ".tns") ? n - 4 : n;
}

bool cartfile_is_cart(const char *file) {
  size_t n = bare(file);
  return ends(file, n, ".p8.png") || ends(file, n, ".p8");
}

void cartfile_name(const char *file, uint8_t name[P8_CARTS_NAME]) {
  const char *slash = strrchr(file, '/');
  if (slash) file = slash + 1;
  size_t n = bare(file);
  if (ends(file, n, ".p8.png")) n -= 7;
  else if (ends(file, n, ".p8")) n -= 3;
  size_t k = n < P8_CARTS_NAME ? n : P8_CARTS_NAME;
  while (k > 0 && k < n && ((uint8_t)file[k] & 0xC0) == 0x80) k--;
  memset(name, 0, P8_CARTS_NAME);
  memcpy(name, file, k);
}

/* ------------------------------------------------------------ P8SCII */
/* The letters .p8 files write P8SCII's symbols with (Unicode; VS: then U+FE0F), codes 0 to 31 and 127 to 255 */
#define VS 0x80000000u
static const uint32_t SYM_LOW[32] = {
  0, 0xb9, 0xb2, 0xb3, 0x2074, 0x2075, 0x2076, 0x2077, 0x2078, 0, 0, 0x1d47, 0x1d9c, 0, 0x1d49, 0x1da0, 0x25ae,
  0x25a0, 0x25a1, 0x2059, 0x2058, 0x2016, 0x25c0, 0x25b6, 0x300c, 0x300d, 0xa5, 0x2022, 0x3001, 0x3002, 0x309b, 0x309c};
static const uint32_t SYM_HIGH[129] = {
  0x25cb, 0x2588, 0x2592, 0x1f431, VS | 0x2b07, 0x2591, 0x273d, 0x25cf, 0x2665, 0x2609, 0xc6c3, 0x2302, VS | 0x2b05,
  0x1f610, 0x266a, VS | 0x1f17e, 0x25c6, 0x2026, VS | 0x27a1, 0x2605, 0x29d7, VS | 0x2b06, 0x2c7, 0x2227, 0x274e,
  0x25a4, 0x25a5, 0x3042, 0x3044, 0x3046, 0x3048, 0x304a, 0x304b, 0x304d, 0x304f, 0x3051, 0x3053, 0x3055, 0x3057,
  0x3059, 0x305b, 0x305d, 0x305f, 0x3061, 0x3064, 0x3066, 0x3068, 0x306a, 0x306b, 0x306c, 0x306d, 0x306e, 0x306f,
  0x3072, 0x3075, 0x3078, 0x307b, 0x307e, 0x307f, 0x3080, 0x3081, 0x3082, 0x3084, 0x3086, 0x3088, 0x3089, 0x308a,
  0x308b, 0x308c, 0x308d, 0x308f, 0x3092, 0x3093, 0x3063, 0x3083, 0x3085, 0x3087, 0x30a2, 0x30a4, 0x30a6, 0x30a8,
  0x30aa, 0x30ab, 0x30ad, 0x30af, 0x30b1, 0x30b3, 0x30b5, 0x30b7, 0x30b9, 0x30bb, 0x30bd, 0x30bf, 0x30c1, 0x30c4,
  0x30c6, 0x30c8, 0x30ca, 0x30cb, 0x30cc, 0x30cd, 0x30ce, 0x30cf, 0x30d2, 0x30d5, 0x30d8, 0x30db, 0x30de, 0x30df,
  0x30e0, 0x30e1, 0x30e2, 0x30e4, 0x30e6, 0x30e8, 0x30e9, 0x30ea, 0x30eb, 0x30ec, 0x30ed, 0x30ef, 0x30f2, 0x30f3,
  0x30c3, 0x30e3, 0x30e5, 0x30e7, 0x25dc, 0x25dd};

/* the length of the UTF-8 letter at d[i], or 0 when it isn't one */
static uint32_t utf8_len(const uint8_t *d, uint32_t n, uint32_t i) {
  uint8_t c = d[i];
  uint32_t k = (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
  if (!k || k > n - i) return 0;
  for (uint32_t j = 1; j < k; j++)
    if ((d[i + j] & 0xC0) != 0x80) return 0;
  return k;
}
static uint32_t utf8_put(uint8_t *o, uint32_t cp) {
  if (cp < 0x800) return o[0] = (uint8_t)(0xC0 | cp >> 6), o[1] = (uint8_t)(0x80 | (cp & 63)), 2;
  if (cp < 0x10000)
    return o[0] = (uint8_t)(0xE0 | cp >> 12), o[1] = (uint8_t)(0x80 | (cp >> 6 & 63)), o[2] = (uint8_t)(0x80 | (cp & 63)), 3;
  o[0] = (uint8_t)(0xF0 | cp >> 18), o[1] = (uint8_t)(0x80 | (cp >> 12 & 63)), o[2] = (uint8_t)(0x80 | (cp >> 6 & 63));
  o[3] = (uint8_t)(0x80 | (cp & 63));
  return 4;
}
/* the P8SCII code of the symbol at d[i] (its length in *len), or -1 */
static int symbol(const uint8_t *d, uint32_t n, uint32_t i, uint32_t *len) {
  uint32_t k = utf8_len(d, n, i);
  if (!k) return -1;
  uint32_t cp = d[i] & (0x7F >> k);
  for (uint32_t j = 1; j < k; j++) cp = cp << 6 | (d[i + j] & 63);
  for (int code = 1; code < 256; code++) {
    uint32_t s = code < 32 ? SYM_LOW[code] : code >= 127 ? SYM_HIGH[code - 127] : 0;
    if ((s & ~VS) != cp || !cp) continue;
    uint8_t u[7]; /* (the same bytes: not a longer way of writing the letter) */
    uint32_t m = utf8_put(u, cp);
    if (s & VS) u[m++] = 0xEF, u[m++] = 0xB8, u[m++] = 0x8F;
    if (m > n - i || memcmp(d + i, u, m)) return -1;
    return *len = m, code;
  }
  return -1;
}
/* a .p8's code made P8SCII: its symbols their codes, other UTF-8 letters left out (PICO-8 has none), and bytes that
   aren't UTF-8 kept (old carts wrote P8SCII as it is) */
static void to_p8scii(const uint8_t *d, uint32_t n, buf_t *out) {
  for (uint32_t i = 0; i < n;) {
    uint8_t c = d[i];
    uint32_t k;
    int code;
    if (c < 0x80) put(out, c), i++;
    else if ((code = symbol(d, n, i, &k)) >= 0) put(out, (uint8_t)code), i += k;
    else if ((k = utf8_len(d, n, i))) i += k;
    else put(out, c), i++;
  }
}

/* ------------------------------------------------------------ .p8 */
static int hexv(uint8_t c) {
  return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}
/* a line's hex digits in pairs (an odd one left out): how many, the first `max` in out */
static uint32_t hexbytes(const uint8_t *s, uint32_t n, uint8_t *out, uint32_t max) {
  uint32_t k = 0;
  int hi = -1;
  for (uint32_t i = 0; i < n; i++) {
    int v = hexv(s[i]);
    if (v < 0) continue;
    if (hi < 0) {
      hi = v;
      continue;
    }
    if (k < max) out[k] = (uint8_t)(hi << 4 | v);
    k++, hi = -1;
  }
  return k;
}

/* a __sfx__ line's 84 bytes as memory (68): 32 notes of 16 bits, then editor mode, speed, loop start, end */
static void sfx_bytes(const uint8_t *b, uint8_t *out) {
  for (int i = 0; i < 16; i++) {
    const uint8_t *g = b + 4 + 5 * i;
    unsigned n[2][4] = {{g[0], g[1] >> 4, g[1] & 15u, g[2] >> 4}, /* (pitch, waveform, volume, effect) */
                        {(unsigned)(g[2] << 4 | g[3] >> 4) & 0xFF, g[3] & 15u, g[4] >> 4, g[4] & 15u}};
    for (int j = 0; j < 2; j++) {
      unsigned v = (n[j][1] > 7 ? 0x8000u : 0) | n[j][3] << 12 | n[j][2] << 9 | (n[j][1] & 7) << 6 | (n[j][0] & 63);
      out[4 * i + 2 * j] = (uint8_t)v, out[4 * i + 2 * j + 1] = (uint8_t)(v >> 8);
    }
  }
  memcpy(out + 64, b, 4);
}

enum { S_NONE = -1, S_LUA, S_GFX, S_GFF, S_LABEL, S_MAP, S_SFX, S_MUSIC, S_OTHER, NOT_TAG };
/* the section a line starts, or NOT_TAG */
static int tag(const uint8_t *s, uint32_t n, int section) {
  static const char *const TAGS[] = {"__lua__", "__gfx__", "__gff__", "__label__", "__map__", "__sfx__", "__music__",
                                     "__gfx8__", "__meta__", "__change_mask__"};
  for (int i = 0; i < (int)(sizeof TAGS / sizeof TAGS[0]); i++)
    if (strlen(TAGS[i]) == n && !memcmp(s, TAGS[i], n)) return i < S_OTHER ? i : S_OTHER;
  if (section != S_LUA && n > 4 && s[0] == '_' && s[1] == '_' && s[n - 2] == '_' && s[n - 1] == '_') return S_OTHER;
  return NOT_TAG;
}

static bool parse_p8(const uint8_t *d, uint32_t n, cartfile_t *c) {
  static const char HEAD[] = "pico-8 cartridge";
  if (n < sizeof HEAD - 1 || memcmp(d, HEAD, sizeof HEAD - 1)) return false;
  uint8_t *rom = c->rom, b[128];
  memset(rom, 0, P8_ROM_SIZE);
  buf_t raw = {0};
  bool lua_lines = false;
  int section = S_NONE, row = 0, music = 0;
  const uint8_t *end = d + n, *s = memchr(d, '\n', n);
  while (s) { /* (the lines after the first, the last one after the last \n, maybe empty) */
    s++;
    const uint8_t *e = memchr(s, '\n', (size_t)(end - s));
    uint32_t len = (uint32_t)((e ? e : end) - s), tl = len;
    while (tl && s[tl - 1] == '\r') tl--;
    int t = tag(s, tl, section);
    if (t != NOT_TAG) {
      section = t, row = 0;
      if (t == S_LABEL) {
        if (!c->label) c->label = malloc(LABEL_PX);
        if (!c->label) return free(raw.p), false;
        memset(c->label, 0, LABEL_PX);
      }
    } else if (section == S_LUA) {
      if (lua_lines) put(&raw, '\n');
      put_n(&raw, s, len), lua_lines = true;
    } else if (section == S_GFX) {
      uint32_t k = hexbytes(s, tl, b, 64);
      for (uint32_t i = 0; i < k && i < 64; i++)
        if (row * 64 + i < 0x2000) rom[row * 64 + i] = (uint8_t)(b[i] << 4 | b[i] >> 4);
      if (k) row++;
    } else if (section == S_GFF || section == S_MAP) {
      uint32_t k = hexbytes(s, tl, b, 128), at = (section == S_GFF ? 0x3000 : 0x2000) + row * 128;
      for (uint32_t i = 0; i < k && i < 128; i++)
        if (at + i < (section == S_GFF ? 0x3100u : 0x3000u)) rom[at + i] = b[i];
      if (k) row++;
    } else if (section == S_SFX) {
      if (hexbytes(s, tl, b, 84) >= 84 && row < 64) sfx_bytes(b, rom + 0x3200 + 68 * row), row++;
    } else if (section == S_MUSIC) {
      if (hexbytes(s, tl, b, 5) >= 5 && row < 64) {
        for (int k = 0; k < 4; k++) rom[0x3100 + 4 * row + k] = (uint8_t)((b[1 + k] & 0x7F) | (b[0] >> k & 1 ? 0x80 : 0));
        music = ++row;
      }
    } else if (section == S_LABEL && c->label) {
      static const char DIGITS[] = "0123456789abcdefghijklmnopqrstuv";
      int x = 0;
      for (uint32_t i = 0; i < tl; i++) {
        const char *at = s[i] ? memchr(DIGITS, s[i], 32) : NULL;
        if (!at) continue;
        if (row < 128 && x < 128) c->label[row * 128 + x] = (uint8_t)(at - DIGITS);
        x++;
      }
      if (x && row < 128) row++;
    }
    s = e;
  }
  for (int at = 0x3100 + 4 * music; at < 0x3200; at += 4) /* (patterns not there: PICO-8's empty ones) */
    rom[at] = 0x41, rom[at + 1] = 0x42, rom[at + 2] = 0x43, rom[at + 3] = 0x44;
  buf_t code = {0};
  to_p8scii(raw.p, raw.n, &code);
  free(raw.p);
  if (raw.full) return free(code.p), false;
  return keep_code(&code, c);
}

/* ------------------------------------------------------------ .p8.png */
/* PICO-8's 32 colours */
static const uint8_t COLORS[32][3] = {
  {0, 0, 0},       {29, 43, 83},    {126, 37, 83},  {0, 135, 81},   {171, 82, 54},   {95, 87, 79},   {194, 195, 199},
  {255, 241, 232}, {255, 0, 77},    {255, 163, 0},  {255, 236, 39}, {0, 228, 54},   {41, 173, 255}, {131, 118, 156},
  {255, 119, 168}, {255, 204, 170}, {41, 24, 20},   {17, 29, 53},   {66, 33, 54},    {18, 83, 89},   {116, 47, 41},
  {73, 51, 59},    {162, 136, 121}, {243, 239, 125}, {190, 18, 80}, {255, 108, 36}, {168, 231, 46}, {0, 181, 67},
  {6, 90, 181},    {117, 70, 101},  {255, 110, 89}, {255, 157, 129}};

static uint32_t dist2(const uint8_t *a, int r, int g, int b) {
  int dr = a[0] - r, dg = a[1] - g, db = a[2] - b;
  return (uint32_t)(dr * dr + dg * dg + db * db);
}
/* the colour a label's pixel is (its low 2 bits held data), else the closest (the first, on a tie) */
static uint8_t label_color(int r, int g, int b) {
  r &= 0xFC, g &= 0xFC, b &= 0xFC;
  for (int k = 0; k < 32; k++)
    if ((COLORS[k][0] & 0xFC) == r && (COLORS[k][1] & 0xFC) == g && (COLORS[k][2] & 0xFC) == b) return (uint8_t)k;
  int best = 0;
  for (int k = 1; k < 32; k++)
    if (dist2(COLORS[k], r, g, b) < dist2(COLORS[best], r, g, b)) best = k;
  return (uint8_t)best;
}

/* a PNG row's filter undone (prev: the row above, done; NULL for the first) */
static void unfilter(uint8_t f, uint8_t *line, const uint8_t *prev, uint32_t n, uint32_t bpp) {
  uint32_t x = 0;
  if (f == 1)
    for (x = bpp; x < n; x++) line[x] = (uint8_t)(line[x] + line[x - bpp]);
  else if (f == 2 && prev)
    for (; x < n; x++) line[x] = (uint8_t)(line[x] + prev[x]);
  else if (f == 3)
    for (; x < n; x++) line[x] = (uint8_t)(line[x] + (((x >= bpp ? line[x - bpp] : 0) + (prev ? prev[x] : 0)) >> 1));
  else if (f == 4) {
    if (!prev) /* (a, then: the one at the left) */
      for (x = bpp; x < n; x++) line[x] = (uint8_t)(line[x] + line[x - bpp]);
    else {
      for (; x < bpp; x++) line[x] = (uint8_t)(line[x] + prev[x]);
      for (; x < n; x++) {
        int a = line[x - bpp], b = prev[x], c = prev[x - bpp], p = a + b - c;
        int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
        line[x] = (uint8_t)(line[x] + (pa <= pb && pa <= pc ? a : pb <= pc ? b : c));
      }
    }
  }
}

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* PICO-8's first packing (":c:"): Lexaloffle's decompress_mini */
static bool unpack_old(const uint8_t *d, uint32_t dn, buf_t *out) {
  static const char LITERALS[] = "^\n 0123456789abcdefghijklmnopqrstuvwxyz!#%(){}[]<>+=/*:;.,~_";
  uint32_t n = d[4] * 256u + d[5], at = 8;
  while (out->n < n && at < dn && !out->full) {
    uint8_t v = d[at++];
    if (v < sizeof LITERALS - 1) {
      if (v) put(out, (uint8_t)LITERALS[v]);
      else if (at < dn) put(out, d[at++]);
      else return false;
      continue;
    }
    if (at >= dn) return false;
    uint32_t off = (v - (uint32_t)(sizeof LITERALS - 1)) * 16 + d[at] % 16, len = d[at] / 16 + 2u;
    at++;
    for (uint32_t i = 0; i < len && out->n < n && !out->full; i++) put(out, off && off <= out->n ? out->p[out->n - off] : 0);
  }
  /* (code that later versions of PICO-8 added at the end) */
  static const char *const FUTURE[] = {
    "if(_update60)_update=function()_update60()_update60()end",
    "if(_update60)_update=function()_update60()_update_buttons()_update60()end"};
  uint8_t *z = out->n ? memchr(out->p, 0, out->n) : NULL;
  if (z) out->n = (uint32_t)(z - out->p);
  for (int i = 0; i < 2; i++) {
    uint32_t k = (uint32_t)strlen(FUTURE[i]);
    if (out->n >= k && !memcmp(out->p + out->n - k, FUTURE[i], k)) out->n -= k;
  }
  return true;
}

/* PICO-8's 0.2.0 packing ("pxa"): Lexaloffle's pxa_decompress */
typedef struct {
  const uint8_t *d;
  uint32_t n, pos, bit;
} bits_t;
static uint32_t bit1(bits_t *b) {
  uint32_t r = b->pos < b->n && (b->d[b->pos] & b->bit) ? 1 : 0;
  if ((b->bit <<= 1) == 256) b->bit = 1, b->pos++;
  return r;
}
static uint32_t val(bits_t *b, int bits) {
  uint32_t v = 0;
  for (int i = 0; i < bits; i++) v |= bit1(b) << i;
  return v;
}
static uint32_t chain(bits_t *b, int link, uint32_t most) {
  uint32_t top = (1u << link) - 1, v = 0, read = 0, vv = top;
  while (vv == top) {
    vv = val(b, link), read += (uint32_t)link, v += vv;
    if (read >= most) break;
  }
  return v;
}
static bool unpack_pxa(const uint8_t *d, uint32_t dn, buf_t *out) {
  uint32_t raw_len = d[4] * 256u + d[5], comp_len = d[6] * 256u + d[7];
  bits_t b = {d, dn, 8, 1};
  uint8_t lit[256];
  for (int i = 0; i < 256; i++) lit[i] = (uint8_t)i;
  while (b.pos < comp_len && out->n < raw_len && !out->full) {
    if (!bit1(&b)) {
      int bits = (3 - (int)chain(&b, 1, 2)) * 5;
      uint32_t num = val(&b, bits), off = num == 0 && bits == 10 ? 0 : num + 1;
      if (!off) { /* (bytes as they are, up to a zero) */
        while (out->n < raw_len && !out->full) {
          uint8_t c = (uint8_t)val(&b, 8);
          if (!c) break;
          put(out, c);
        }
      } else {
        uint32_t len = chain(&b, 3, 100000) + 3;
        for (uint32_t i = 0; i < len && out->n < raw_len && !out->full; i++)
          put(out, off <= out->n ? out->p[out->n - off] : 0);
      }
    } else {
      uint32_t pos = 0;
      int bits = 0, safety = 0;
      while (bit1(&b) && safety < 16) safety++, pos += 1u << (4 + bits), bits++;
      pos += val(&b, bits + 4);
      if (pos > 255) return false;
      uint8_t c = lit[pos];
      put(out, c);
      memmove(lit + 1, lit, pos);
      lit[0] = c;
    }
  }
  return true;
}

static bool parse_png(const uint8_t *d, uint32_t n, cartfile_t *c) {
  uint32_t at = 8, w = 0, h = 0;
  uint8_t ctype = 0;
  bool head = false, ok = false;
  buf_t idat = {0}, code = {0};
  uint8_t *raw = NULL, *cart = NULL;
  void *tables = NULL;
  while ((uint64_t)at + 8 <= n) {
    uint32_t len = be32(d + at), from = at + 8, avail = n - from < len ? n - from : len;
    const uint8_t *kind = d + at + 4, *body = d + from;
    if (!memcmp(kind, "IHDR", 4)) {
      if (avail < 13) goto done;
      w = be32(body), h = be32(body + 4), ctype = body[9], head = true;
      if (body[8] != 8 || (ctype != 2 && ctype != 6) || body[12]) goto done; /* (8 bits, RGB or RGBA, no interlacing) */
    } else if (!memcmp(kind, "IDAT", 4)) {
      put_n(&idat, body, avail);
    } else if (!memcmp(kind, "IEND", 4)) {
      break;
    }
    if ((uint64_t)from + len + 4 > n) break;
    at = from + len + 4;
  }
  if (!head || w != 160 || h != 205 || idat.full || idat.n < 2) goto done; /* (PICO-8's carts are 160 x 205) */
  /* the pixels: zlib's header, DEFLATE, then each row's filter undone */
  uint32_t bpp = ctype == 6 ? 4 : 3, stride = w * bpp, size = h * (stride + 1);
  uint8_t cmf = idat.p[0], flg = idat.p[1];
  if ((cmf & 15) != 8 || (cmf << 8 | flg) % 31 || flg & 0x20) goto done;
  raw = malloc(size), cart = malloc(CART_BYTES + 32), tables = malloc(np_inflate_tables_size());
  if (!raw || !cart || !tables || np_inflate(raw, size, idat.p + 2, idat.n - 2, tables) != (int)size) goto done;
  for (uint32_t y = 0; y < h; y++) {
    uint8_t *line = raw + y * (stride + 1) + 1, f = line[-1];
    unfilter(f, line, y ? line - (stride + 1) : NULL, stride, bpp);
  }
  /* each pixel's byte */
  uint8_t *out = cart;
  for (uint32_t y = 0; y < h; y++) {
    const uint8_t *px = raw + y * (stride + 1) + 1;
    for (uint32_t x = 0; x < w; x++, px += bpp)
      *out++ = (uint8_t)((bpp == 4 ? px[3] & 3 : 3) << 6 | (px[0] & 3) << 4 | (px[1] & 3) << 2 | (px[2] & 3));
  }
  memcpy(c->rom, cart, P8_ROM_SIZE);
  const uint8_t *packed = cart + CODE_AT;
  uint32_t pn = CART_BYTES - CODE_AT;
  if (!memcmp(packed, ":c:\0", 4)) {
    if (!unpack_old(packed, pn, &code)) goto done;
  } else if (!memcmp(packed, "\0pxa", 4)) {
    if (!unpack_pxa(packed, pn, &code)) goto done;
  } else {
    put_n(&code, packed, pn);
  }
  if (code.full || !(c->label = malloc(LABEL_PX))) goto done;
  uint32_t last = ~0u;
  uint8_t k = 0;
  for (int y = 0; y < 128; y++) {
    const uint8_t *px = raw + (24 + y) * (stride + 1) + 1 + 16 * bpp;
    for (int x = 0; x < 128; x++, px += bpp) {
      uint32_t rgb = (uint32_t)(px[0] & 0xFC) << 16 | (px[1] & 0xFC) << 8 | (px[2] & 0xFC);
      if (rgb != last) last = rgb, k = label_color(px[0], px[1], px[2]);
      c->label[y * 128 + x] = k;
    }
  }
  uint8_t *z = code.n ? memchr(code.p, 0, code.n) : NULL; /* (up to its first zero) */
  if (z) code.n = (uint32_t)(z - code.p);
  ok = keep_code(&code, c);
  code.p = NULL;
done:
  free(idat.p), free(code.p), free(raw), free(cart), free(tables);
  return ok;
}

/* ------------------------------------------------------------ a cart, the table */
bool cartfile_read(const uint8_t *data, uint32_t n, cartfile_t *c) {
  static const uint8_t PNG[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  c->code = c->label = NULL, c->code_len = 0;
  bool ok = n >= 8 && !memcmp(data, PNG, 8) ? parse_png(data, n, c) : parse_p8(data, n, c);
  if (!ok) cartfile_free(c);
  return ok;
}

void cartfile_free(cartfile_t *c) {
  free(c->code), free(c->label);
  c->code = c->label = NULL, c->code_len = 0;
}

/* the label as the table has it: the 16 colours it uses most (on a tie, the lower first), then its pixels, each the
   index of its colour among those, else of the closest of them (the first, on a tie) */
static void label_bytes(const uint8_t *label, uint8_t *out) {
  uint32_t use[32] = {0};
  for (int i = 0; i < LABEL_PX; i++) use[label[i] & 31]++;
  int keep[16], n = 0;
  bool taken[32] = {0};
  for (; n < 16; n++) {
    int best = -1;
    for (int k = 0; k < 32; k++)
      if (!taken[k] && use[k] && (best < 0 || use[k] > use[best])) best = k;
    if (best < 0) break;
    taken[best] = true, keep[n] = best;
  }
  if (!n) keep[n++] = 0;
  for (int i = n; i < 16; i++) keep[i] = 0;
  uint8_t near[32];
  for (int k = 0; k < 32; k++) {
    int best = -1;
    for (int i = 0; i < 16 && best < 0; i++)
      if (keep[i] == k) best = i;
    if (best < 0) {
      best = 0;
      for (int i = 1; i < 16; i++)
        if (dist2(COLORS[keep[i]], COLORS[k][0], COLORS[k][1], COLORS[k][2]) <
            dist2(COLORS[keep[best]], COLORS[k][0], COLORS[k][1], COLORS[k][2]))
          best = i;
    }
    near[k] = (uint8_t)best;
  }
  for (int i = 0; i < 16; i++) out[i] = (uint8_t)((keep[i] & 15) | (keep[i] >= 16 ? 0x80 : 0));
  for (int i = 0; i < LABEL_PX; i += 2) out[16 + i / 2] = (uint8_t)(near[label[i] & 31] | near[label[i + 1] & 31] << 4);
}

static void wr32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}
static void align4(buf_t *t) {
  static const uint8_t zeros[3];
  put_n(t, zeros, -t->n & 3);
}

uint8_t *cartfile_table(const cartfile_t *carts, int n, uint32_t *size) {
  buf_t t = {0};
  uint8_t *label = malloc(P8_LABEL_SIZE);
  if (!label || !grow(&t, 12 + P8_CARTS_ENTRY * (uint32_t)n)) return free(label), free(t.p), NULL;
  memset(t.p, 0, 12 + P8_CARTS_ENTRY * (size_t)n);
  wr32(t.p, P8_CARTS_MAGIC), wr32(t.p + 4, P8_CARTS_VERSION), wr32(t.p + 8, (uint32_t)n);
  t.n = 12 + P8_CARTS_ENTRY * (uint32_t)n;
  for (int i = 0; i < n; i++) {
    const cartfile_t *c = &carts[i];
    uint32_t rom, code, at = 0;
    align4(&t), rom = t.n, put_n(&t, c->rom, P8_ROM_SIZE);
    align4(&t), code = t.n, put_n(&t, c->code, c->code_len);
    if (c->label) label_bytes(c->label, label), align4(&t), at = t.n, put_n(&t, label, P8_LABEL_SIZE);
    if (t.full) break;
    uint8_t *e = t.p + 12 + P8_CARTS_ENTRY * i;
    wr32(e, rom), wr32(e + 4, code), wr32(e + 8, c->code_len), wr32(e + 12, at);
    memcpy(e + 16, c->name, P8_CARTS_NAME);
  }
  align4(&t);
  free(label);
  if (t.full) return free(t.p), NULL;
  *size = t.n;
  return t.p;
}
