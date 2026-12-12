/* Doom: the platform (the calculator, or a computer for tests).
 *
 * plat_eadk.c: the calculator's EADK display, keyboard, time and files.
 * plat_host.c: a frame buffer that tests save as images, scripted keys and
 * simulated time (tests/play.c). */
#ifndef DOOM_PLAT_H
#define DOOM_PLAT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PLAT_W 320
#define PLAT_H 240

/* the keys held now, one bit each (the calculator's eadk_key_* numbers) */
uint64_t plat_keys(void);
uint32_t plat_millis(void);
void plat_sleep(uint32_t ms);
void plat_push(int x, int y, int w, int h, const uint16_t *px);
void plat_fill(int x, int y, int w, int h, uint16_t c);
/* waits for the display's next refresh to start (false if it cannot tell) */
bool plat_vblank(void);
/* what the display shows, back */
void plat_pull(int x, int y, int w, int h, uint16_t *px);
bool plat_save(const char *name, const void *data, uint32_t len);
const uint8_t *plat_load(const char *name, uint32_t *len);   /* NULL if absent */
bool plat_remove(const char *name);
void plat_begin(void);
int plat_end(void);
/* an N0110 or N0115 (216 MHz, the N0120 has 550) */
bool plat_slow(void);
#endif
