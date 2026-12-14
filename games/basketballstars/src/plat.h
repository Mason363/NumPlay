#ifndef BSTAR_PLAT_H
#define BSTAR_PLAT_H

#include <stdbool.h>
#include <stdint.h>

#define SCR_W 320
#define SCR_H 240

enum {
  KEY_LEFT     = 1u << 0,
  KEY_UP       = 1u << 1,
  KEY_DOWN     = 1u << 2,
  KEY_RIGHT    = 1u << 3,
  KEY_OK       = 1u << 4,
  KEY_BACK     = 1u << 5,
  KEY_HOME     = 1u << 6,
  KEY_SHIFT    = 1u << 7,  /* dash */
  KEY_SUPER    = 1u << 8,  /* Var or Toolbox */
  /* two players: player 1 on the keys left of the arrows, player 2 on the arrows, OK and the delete key */
  KEY_P1_LEFT  = 1u << 9,  /* ln */
  KEY_P1_RIGHT = 1u << 10, /* i */
  KEY_P1_UP    = 1u << 11, /* x,n,t */
  KEY_P1_DOWN  = 1u << 12, /* log */
  KEY_P1_ACT   = 1u << 13, /* shift */
  KEY_P1_SUPER = 1u << 14, /* alpha */
  KEY_P2_SUPER = 1u << 15, /* delete */
};

uint32_t plat_keys(void);
uint64_t plat_ms(void);
void     plat_sleep_ms(uint32_t ms);
void     plat_wait_vblank(void);
void     plat_push_rect(int x, int y, int w, int h, const uint16_t *px);
void     plat_fill_rect(int x, int y, int w, int h, uint16_t col);
bool     plat_storage_read(const char *name, void *buf, uint32_t max_len, uint32_t *out_len);
bool     plat_storage_write(const char *name, const void *buf, uint32_t len);

#endif
