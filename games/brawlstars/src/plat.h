#ifndef BS_PLAT_H
#define BS_PLAT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
  KEY_LEFT    = 1u << 0,
  KEY_UP      = 1u << 1,
  KEY_DOWN    = 1u << 2,
  KEY_RIGHT   = 1u << 3,
  KEY_OK      = 1u << 4,
  KEY_BACK    = 1u << 5,
  KEY_HOME    = 1u << 6,
  KEY_SHIFT   = 1u << 7,
  KEY_ALPHA   = 1u << 8,
  KEY_TOOLBOX = 1u << 9,
};

uint32_t plat_keys(void);
uint32_t plat_millis(void);
void plat_msleep(uint32_t ms);
bool plat_storage_read(const char *name, void *dst, size_t max_len, size_t *out_len);
bool plat_storage_write(const char *name, const void *src, size_t len);
#endif
