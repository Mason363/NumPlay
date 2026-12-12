/* Progress persistence: on the calculator, a save of NumPlay's (np_file.h). */
#include <string.h>
#include "save.h"

Progress progress;


#if defined(HOST) || defined(NO_STORAGE)
#ifdef HOST
#include <stdio.h>
#include <stdlib.h>
#endif
void save_load(void) {
  memset(&progress, 0, sizeof progress);
#ifdef HOST
  const char *f = getenv("ND_SAVE");
  FILE *fp = f ? fopen(f, "rb") : 0;
  if (fp) {
    if (fread(&progress, sizeof progress, 1, fp) != 1) memset(&progress, 0, sizeof progress);
    fclose(fp);
  }
#endif
}
void save_store(void) {
#ifdef HOST
  const char *f = getenv("ND_SAVE");
  FILE *fp = f ? fopen(f, "wb") : 0;
  if (fp) {
    fwrite(&progress, sizeof progress, 1, fp);
    fclose(fp);
  }
#endif
}
#else

#include "../../common/epsilon_app.h"
#include "../../common/epsilon_files.h"
#include "../../common/np_file.h"

/* "drivemad.sav": a magic number, then the progress (a line of numplay_saves.py, np_file.h) */
#define SAVE_NAME "drivemad.sav"
#define SAVE_MAGIC 0x444Du

void save_load(void) {
  uint8_t d[2 + sizeof progress];
  memset(&progress, 0, sizeof progress);
  if (np_file_read(SAVE_NAME, d, sizeof d) != (int32_t)sizeof d || (d[0] | d[1] << 8) != SAVE_MAGIC) return;
  memcpy(&progress, d + 2, sizeof progress);
}

void save_store(void) {
  uint8_t d[2 + sizeof progress] = {(uint8_t)SAVE_MAGIC, SAVE_MAGIC >> 8};
  memcpy(d + 2, &progress, sizeof progress);
  np_file_write(SAVE_NAME, d, sizeof d);
}
#endif
