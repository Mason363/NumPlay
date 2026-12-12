/* A NumPlay game's save: a line of numplay_saves.py (np_saves.h), shared by the game inside NumPlay and on its own.
 *   np_file_read(name, out, cap)   its size (more than cap: its first cap bytes read), or -1 when there is none
 *   np_file_write(name, data, len) false when there is no room (then what was there stays)
 *   np_file_remove(name)           false if it couldn't go
 * Inside NumPlay (NP_MODULE) they are NumPlay's (launcher/src/storage.c); on its own the game brings them (include
 * epsilon_files.h first). On the TI-84 Plus CE, where each game has a file of its own and its stack is small, a save
 * stays a record. Include in one file. */
#ifndef NP_FILE_H
#define NP_FILE_H
#include <stdbool.h>
#include <stdint.h>
#if NP_MODULE
int32_t np_file_read(const char *name, void *out, uint32_t cap);
bool np_file_write(const char *name, const void *data, uint32_t len);
bool np_storage_delete(const char *name);
#define np_file_remove np_storage_delete
#elif defined(__ez80__) /* (not static: launcher/src/np.h may have declared it) */
int32_t np_file_read(const char *name, void *out, uint32_t cap) {
  uint32_t n;
  const uint8_t *d = ef_read(name, &n);
  if (!d) return -1;
  for (uint32_t i = 0; i < n && i < cap; i++) ((uint8_t *)out)[i] = d[i];
  return (int32_t)n;
}
#define np_file_write ef_write
#define np_file_remove ef_remove
#else
#define NP_SAVES_IMPL
#include "np_saves.h"
int32_t np_file_read(const char *name, void *out, uint32_t cap) { /* (not static, as above) */
  return np_save_read(NP_SAVES_NUMPLAY, name, out, cap);
}
bool np_file_write(const char *name, const void *data, uint32_t len) {
  return np_save_write(NP_SAVES_NUMPLAY, name, data, len);
}
static inline bool np_file_remove(const char *name) { return np_save_remove(NP_SAVES_NUMPLAY, name); }
#endif
#endif
