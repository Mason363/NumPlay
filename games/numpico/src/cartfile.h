/* PICO-8 carts read from their files (cartfile.c), into NumPico's table (carts.h): on the targets where the carts
 * are files (carts_port.c), and in the tests. The same bytes as tools/p8cart.py makes. */
#ifndef NP8_CARTFILE_H
#define NP8_CARTFILE_H
#include <stdbool.h>
#include <stdint.h>
#include "carts.h"

typedef struct {
  uint8_t name[P8_CARTS_NAME]; /* (zero-padded) */
  uint8_t rom[P8_ROM_SIZE];
  uint8_t *code;               /* its Lua code in P8SCII */
  uint32_t code_len;
  uint8_t *label;              /* 128 x 128 of PICO-8's 32 colours, or NULL */
} cartfile_t;

/* a cart's name from its file's: without its folder, .tns, .p8.png or .p8, at most 48 bytes of whole letters */
void cartfile_name(const char *file, uint8_t name[P8_CARTS_NAME]);
/* true when the file's name ends with .p8 or .p8.png (and maybe .tns), in any case */
bool cartfile_is_cart(const char *file);
/* a .p8 or .p8.png file's n bytes read into c (its name left as it is); false when it isn't a cart */
bool cartfile_read(const uint8_t *data, uint32_t n, cartfile_t *c);
void cartfile_free(cartfile_t *c);
/* the table of n carts (malloc'd), its size in *size; NULL without the memory */
uint8_t *cartfile_table(const cartfile_t *carts, int n, uint32_t *size);

#ifdef NP_PORT /* (carts_port.c) */
/* the folder the carts are in */
const char *carts_port_folder(void);
/* its carts as a table, read the first time (NULL: none), its size in *size; freed by carts_port_free */
const uint8_t *carts_port_table(uint32_t *size);
void carts_port_free(void);
#endif
#endif
