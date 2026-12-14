#ifndef GOI_PLAT_H
#define GOI_PLAT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
  KB_LEFT    = 1u << 0,
  KB_UP      = 1u << 1,
  KB_DOWN    = 1u << 2,
  KB_RIGHT   = 1u << 3,
  KB_OK      = 1u << 4,
  KB_BACK    = 1u << 5,
  KB_HOME    = 1u << 6,
  KB_SHIFT   = 1u << 7,
  KB_TOOLBOX = 1u << 8,
};

uint32_t plat_keys(void);
uint32_t plat_millis(void);
void plat_sleep(uint32_t ms);
void plat_push(int x, int y, int w, int h, const uint16_t *px);
bool plat_save(const char *name, const void *data, uint32_t len);
const uint8_t *plat_load(const char *name, uint32_t *len);
void plat_begin(void);
int plat_end(void);
#endif
