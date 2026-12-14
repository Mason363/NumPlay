/* What Retro Bowl needs from the calculator. */
#ifndef RB_PLAT_H
#define RB_PLAT_H
#include <stdbool.h>
#include <stdint.h>

enum {
  KB_OK = 1u << 0,    /* OK, EXE */
  KB_UP = 1u << 1,    /* also 8 */
  KB_DOWN = 1u << 2,  /* also 2 */
  KB_LEFT = 1u << 3,  /* also 4 */
  KB_RIGHT = 1u << 4, /* also 6 */
  KB_BACK = 1u << 5,  /* Back, backspace */
  KB_HOME = 1u << 6,
  KB_SHIFT = 1u << 7,
  KB_ALPHA = 1u << 8,
  KB_TOOL = 1u << 9,  /* toolbox, var */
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
