/* NumPico on NumPlay's other targets (platform/): the carts are files in a folder, read once into the table main.c
 * reads (cartfile.c), after the carts built in (CARTS).
 *
 * The folder: NP_CARTS, or numpico in the folder of NumPlay's files (NP_SAVES, ~/.numplay on a computer,
 * /documents/numpico on a TI-Nspire, where a file's name ends with .tns). Its .p8 and .p8.png files, in the order of
 * their names, P8_MAX_CARTS at most. */
#ifdef NP_PORT
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cartfile.h"
#include "np_port.h"

#ifdef _TINSPIRE /* (the OS's own file calls: newlib's fopen leaves its FILE pool on the OS's heap till a restart) */
#define F_FILE NUC_FILE
#define F_OPEN nuc_fopen
#define F_SEEK nuc_fseek
#define F_TELL nuc_ftell
#define F_READ nuc_fread
#define F_CLOSE nuc_fclose
#else
#define F_FILE FILE
#define F_OPEN fopen
#define F_SEEK fseek
#define F_TELL ftell
#define F_READ fread
#define F_CLOSE fclose
#endif

#define FILE_MAX (8u << 20)
#define NAMES_MAX 256

const char *carts_port_folder(void) {
  static char path[512];
  if (path[0]) return path;
  const char *env = getenv("NP_CARTS"), *saves = getenv("NP_SAVES"), *home = getenv("HOME");
  if (!home) home = getenv("USERPROFILE");
  if (env) snprintf(path, sizeof path, "%s", env);
  else if (!strcmp(np_target(), "nspire")) snprintf(path, sizeof path, "/documents/numpico");
  else if (saves) snprintf(path, sizeof path, "%s/numpico", saves);
  else snprintf(path, sizeof path, "%s/.numplay/numpico", home ? home : ".");
  return path;
}

static uint8_t *read_file(const char *path, uint32_t *n) {
  F_FILE *f = F_OPEN(path, "rb");
  if (!f) return NULL;
  long size = F_SEEK(f, 0, SEEK_END) ? -1 : F_TELL(f);
  uint8_t *d = size > 0 && size <= (long)FILE_MAX && !F_SEEK(f, 0, SEEK_SET) ? malloc((size_t)size) : NULL;
  if (d && F_READ(d, 1, (size_t)size, f) != (size_t)size) free(d), d = NULL;
  F_CLOSE(f);
  *n = (uint32_t)size;
  return d;
}

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int by_name(const void *a, const void *b) {
  const unsigned char *x = *(const unsigned char *const *)a, *y = *(const unsigned char *const *)b;
  while (*x && lower(*x) == lower(*y)) x++, y++;
  int d = lower(*x) - lower(*y);
  return d ? d : strcmp(*(const char *const *)a, *(const char *const *)b);
}

static uint8_t *table;
static uint32_t table_size;

const uint8_t *carts_port_table(uint32_t *size) {
  if (table) return *size = table_size, table;
  *size = 0;
  char *names[NAMES_MAX];
  int n = 0;
  DIR *dir = opendir(carts_port_folder());
  for (struct dirent *e; dir && n < NAMES_MAX && (e = readdir(dir));)
    if (cartfile_is_cart(e->d_name) && (names[n] = malloc(strlen(e->d_name) + 1))) strcpy(names[n++], e->d_name);
  if (dir) closedir(dir);
  qsort(names, (size_t)n, sizeof names[0], by_name);
  cartfile_t *carts = n ? calloc(P8_MAX_CARTS, sizeof *carts) : NULL;
  int kept = 0;
  for (int i = 0; carts && i < n && kept < P8_MAX_CARTS; i++) {
    char path[600];
    uint32_t len = 0;
    snprintf(path, sizeof path, "%s/%s", carts_port_folder(), names[i]);
    uint8_t *d = read_file(path, &len);
    if (d && cartfile_read(d, len, &carts[kept])) cartfile_name(names[i], carts[kept++].name);
    free(d);
  }
  for (int i = 0; i < n; i++) free(names[i]);
  if (kept) table = cartfile_table(carts, kept, &table_size), *size = table_size;
  for (int i = 0; i < kept; i++) cartfile_free(&carts[i]);
  free(carts);
  return table;
}

void carts_port_free(void) {
  free(table);
  table = NULL, table_size = 0;
}
#endif
