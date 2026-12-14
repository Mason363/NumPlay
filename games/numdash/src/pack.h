/* NumPlay's NumDash (no ND_EXTRA_LEVELS): the sprites and tile programs only
 * one level draws are packed (src/pack.c, tools/pack.py), and unpacked into
 * nd_pool when that level loads. Their offsets say so: IN_POOL_SPRITE in a
 * Sprite's off, IN_POOL_PROG in tile_prog_off, the rest an offset in nd_pool. */
#ifndef NUMDASH_PACK_H
#define NUMDASH_PACK_H
#include "assets_lv.h"
#include "level.h"
#define ND_POOL (!ND_EXTRA_LEVELS)
#if ND_POOL
#define IN_POOL_SPRITE 0x80000000u
#define IN_POOL_PROG 0x8000u
typedef struct { const uint8_t *data; uint16_t len, size; } LevelPack;
extern const LevelPack level_packs[LEVEL_COUNT];
extern uint8_t nd_pool[];
#endif

static inline const uint8_t *sprite_data(const Sprite *s, const uint8_t *blob) {
#if ND_POOL
  if (s->off & IN_POOL_SPRITE) return nd_pool + (s->off & ~IN_POOL_SPRITE);
#endif
  return blob + s->off;
}

static inline const uint8_t *tile_prog(unsigned prog) {
  unsigned off = tile_prog_off[prog];
#if ND_POOL
  if (off & IN_POOL_PROG) return nd_pool + (off & ~IN_POOL_PROG);
#endif
  return tile_prog_data + off;
}
#endif
