/* The calculator's file list, changed by the games' own code (games/common/epsilon_files.h) and the saves' packer
 * (games/common/np_lz.h), built for this computer: tests/test_saves.py runs the same changes through
 * customize/saves.js and wants the same bytes.
 *
 * Reads commands from stdin, one a line, and answers each with a line:
 *   size N        a list of N bytes, empty                 -> "ok"
 *   w NAME HEX    ef_write(NAME, the bytes; "-" for none)  -> "1" or "0", then the list's checksum
 *   r NAME        ef_remove(NAME)                          -> "1" or "0", then the list's checksum
 *   dump          the whole list                           -> its bytes in hex
 *   load HEX      the whole list given                     -> "ok"
 *   pack HEX      np_lz_pack of the bytes                  -> the packed bytes in hex ("-" for none)
 * and a game's saves in one script (games/common/np_saves.h):
 *   sw PY NAME HEX np_save_write                           -> "1" or "0", then the list's checksum
 *   sr PY NAME CAP np_save_read into CAP bytes             -> its size and the bytes read in hex, or "-1"
 *   sl PY NAME CAP FIRST  np_save_load, good if it starts with byte FIRST (hex): as sr
 *   sx PY NAME     np_save_remove                          -> "1" or "0", then the list's checksum
 *   room PY NAME   np_save_room                            -> the room it takes
 *   sd PY PREFIX   np_save_drop_lines                      -> "1" or "0", then the list's checksum
 *   ss PY          np_save_drop_struck                     -> "1" or "0", then the list's checksum */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* (in place of games/common/epsilon_app.h: the files are here, and nothing remembers the last one looked up,
 * as on the calculators that aren't the NumWorks, so a file in the middle can always go) */
#define EPSILON_APP_H
#define NP_PORT 1
static uint8_t *store;
static uint32_t store_size;
static uint8_t *epsilon_storage(uint32_t *size) {
  *size = store_size;
  return store;
}
static void np_storage_changed(void) {}
#include "../../games/common/epsilon_files.h"
#include "../../games/common/np_lz.h"
#define NP_SAVES_IMPL
#include "../../games/common/np_saves.h"

static uint8_t first; /* (sl's good saves start with it) */
static bool starts(const void *data, uint32_t len) { return len && *(const uint8_t *)data == first; }

static uint32_t sum(void) { /* FNV-1a */
  uint32_t h = 0x811C9DC5u;
  for (uint32_t i = 0; i < store_size; i++) h = (h ^ store[i]) * 0x01000193u;
  return h;
}
static uint32_t unhex(const char *s, uint8_t *out) {
  uint32_t n = 0;
  if (s[0] == '-') return 0;
  for (; s[0] && s[1] && s[0] != '\n'; s += 2) {
    unsigned v;
    sscanf(s, "%2x", &v);
    out[n++] = (uint8_t)v;
  }
  return n;
}

int main(void) {
  static char line[400000], name[128];
  static uint8_t data[70000], packed[NP_LZ_BOUND(70000)];
  static uint16_t table[NP_LZ_HASH];
  while (fgets(line, sizeof line, stdin)) {
    char *arg = strchr(line, ' ');
    if (arg) *arg++ = 0;
    if (!strncmp(line, "size", 4)) {
      free(store);
      store_size = (uint32_t)atoi(arg);
      store = calloc(store_size, 1);
      puts("ok");
    } else if (!strcmp(line, "w")) {
      char *hex = strchr(arg, ' ');
      *hex++ = 0;
      snprintf(name, sizeof name, "%s", arg);
      uint32_t n = unhex(hex, data);
      int done = ef_write(name, n ? data : NULL, n); /* (before sum(): a call's arguments go in no set order) */
      printf("%d %08x\n", done, (unsigned)sum());
    } else if (!strcmp(line, "r")) {
      arg[strcspn(arg, "\n")] = 0;
      int done = ef_remove(arg);
      printf("%d %08x\n", done, (unsigned)sum());
    } else if (!strcmp(line, "load")) {
      unhex(arg, store);
      puts("ok");
    } else if (!strcmp(line, "ss")) {
      arg[strcspn(arg, "\n")] = 0;
      int done = np_save_drop_struck(arg);
      printf("%d %08x\n", done, (unsigned)sum());
    } else if (!strncmp(line, "dump", 4)) {
      for (uint32_t i = 0; i < store_size; i++) printf("%02x", store[i]);
      putchar('\n');
    } else if (!strcmp(line, "sw") || !strcmp(line, "sr") || !strcmp(line, "sl") || !strcmp(line, "sx") || !strcmp(line, "sd") ||
               !strcmp(line, "room")) {
      char *nm = strchr(arg, ' '), *rest;
      *nm++ = 0;
      nm[strcspn(nm, " \n")] = 0;
      rest = nm + strlen(nm) + 1;
      if (line[1] == 'w') {
        uint32_t n = unhex(rest, data);
        int done = np_save_write(arg, nm, data, n);
        printf("%d %08x\n", done, (unsigned)sum());
      } else if (line[1] == 'x' || line[1] == 'd') {
        int done = line[1] == 'x' ? np_save_remove(arg, nm) : np_save_drop_lines(arg, nm);
        printf("%d %08x\n", done, (unsigned)sum());
      } else if (line[0] == 'r') {
        printf("%u\n", (unsigned)np_save_room(arg, nm));
      } else {
        uint32_t cap = (uint32_t)strtoul(rest, &rest, 10);
        first = (uint8_t)strtoul(rest, NULL, 16);
        int32_t got = line[1] == 'l' ? np_save_load(arg, nm, data, cap, starts) : np_save_read(arg, nm, data, cap);
        printf("%d ", (int)got);
        for (int32_t i = 0; i < got && (uint32_t)i < cap; i++) printf("%02x", data[i]);
        printf(" %08x\n", (unsigned)sum());
      }
    } else if (!strcmp(line, "pack")) {
      uint32_t n = unhex(arg, data), p = np_lz_pack(data, n, packed, table);
      if (!p) putchar('-');
      for (uint32_t i = 0; i < p; i++) printf("%02x", packed[i]);
      putchar('\n');
    }
    fflush(stdout);
  }
  return 0;
}
