/* What is kept (save.h): coins, the best score and distance, upgrades, wings and head starts, objectives, in
 * templerun.sav, a line of a Python script, templerun_saves.py (games/common/np_saves.h): installing apps from the
 * NumWorks website keeps only Python scripts. */
#include <string.h>
#include "game.h"
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

#define SAVE_NAME "templerun.sav"
#define COPY_NAME "templerun_saves.py"
#define MAGIC 0x31524E54u   /* "TNR1" */
#define VERSION 1

typedef struct {
  uint32_t magic, version, size;
  Progress p;
} SaveFile;

static void fresh(void) {
  memset(&pg, 0, sizeof pg);
  pg.multiplier = 10;   /* (the game's: 10, one more an objective) */
}

static bool valid(const SaveFile *f) {
  if (f->magic != MAGIC || f->version != VERSION || f->size != sizeof(Progress) || f->p.multiplier < 10) return false;
  for (int i = 0; i < UP_COUNT; i++)
    if (f->p.up[i] > UP_MAX) return false;
  return true;
}

static bool file_ok(const void *d, uint32_t n) { return n == sizeof(SaveFile) && valid(d); }

void save_load(void) {
  static SaveFile f;
  if (np_save_load(COPY_NAME, SAVE_NAME, &f, sizeof f, file_ok) == sizeof f && valid(&f)) pg = f.p;
  else fresh();
}

bool save_write(void) {
  SaveFile f;
  memset(&f, 0, sizeof f);
  f.magic = MAGIC, f.version = VERSION, f.size = sizeof(Progress), f.p = pg;
  return np_save_write(COPY_NAME, SAVE_NAME, &f, sizeof f);
}
