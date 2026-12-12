/* What is kept (save.h): coins, keys, the best score, items, upgrades, characters, boards and missions, in
 * subway.sav, a line of a Python script, subway_saves.py (games/common/np_saves.h): installing apps from the
 * NumWorks website keeps only Python scripts. */
#include <string.h>
#include "game.h"
#include "plat.h"
#include "../../common/np_saves.h"
#include "save.h"

#define SAVE_NAME "subway.sav"
#define COPY_NAME "subway_saves.py"
#define MAGIC 0x31425553u   /* "SUB1" */

typedef struct {
  uint32_t magic, size;
  Progress p;
} SaveFile;

static void fresh(void) {
  memset(&pg, 0, sizeof pg);
  pg.chars = 1, pg.ownboards = 1;
  pg.boards = 3;   /* a few to start with, as the game gives */
}

static bool valid(const SaveFile *f) {
  return f->magic == MAGIC && f->size == sizeof(Progress) && f->p.character < NCHARS && f->p.board < NBOARDS &&
         (f->p.chars & 1 << f->p.character) && (f->p.ownboards & 1 << f->p.board);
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
  f.magic = MAGIC, f.size = sizeof(Progress), f.p = pg;
  return np_save_write(COPY_NAME, SAVE_NAME, &f, sizeof f);
}
