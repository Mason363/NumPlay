#ifndef SLITHER_PLAT_H
#define SLITHER_PLAT_H

#include <stdbool.h>
#include <stdint.h>

#define SCR_W 320
#define SCR_H 240

enum {
  KEY_LEFT  = 1u << 0,
  KEY_UP    = 1u << 1,
  KEY_DOWN  = 1u << 2,
  KEY_RIGHT = 1u << 3,
  KEY_OK    = 1u << 4,
  KEY_BACK  = 1u << 5,
  KEY_HOME  = 1u << 6,
  KEY_BOOST = 1u << 7,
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
