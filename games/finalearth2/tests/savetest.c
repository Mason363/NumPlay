/* Saves cities and loads them back: the same city, which then runs on. The save a line of finalearth2_saves.py, an
 * older version's file taken in, a full storage, a broken line. */
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "../src/bld.h"
#include "../src/save.h"
#include "../src/scratch.h"
#include "../src/story.h"

void host_save_dir(const char *d);
extern bool host_storage_full;
static uint8_t buf[1 << 17];

/* the save's size in its line, 0 if none */
static uint32_t line_size(void) {
  np_save_reader r;
  uint32_t size;
  return np_save_open(FE_SAVES, "finalearth2.sav", &r, &size) ? size : 0;
}

static unsigned long city_sum(void) {
  unsigned long h = (unsigned long)ncits * 31 + (unsigned long)perm_count() * 7 + (unsigned long)city.timeSinceStart;
  for (int i = 1; i < MAX_CITS; i++)
    if (cits[i].flags & CF_ALIVE) h = h * 131 + cits[i].home * 3 + cits[i].job * 5 + cits[i].inPermanent;
  return h;
}

int main(int argc, char **argv) {
  static Scratch scr;
  scratch = &scr;
  const char *dir = argc > 1 ? argv[1] : "build/savetest_out";
  mkdir(dir, 0755);
  host_save_dir(dir);
  int bad = 0;
  for (int s = 0; s < nstories; s++) {
    rnd_seed(99 + s);
    story_new_city(s, NULL);
    for (int t = 0; t < 2000; t++) sim_tick(1.0f);
    unsigned long before = city_sum();
    double food = city.materials.m[M_FOOD];
    if (!save_game()) { printf("%s: save failed\n", stories[s].link); bad++; continue; }
    uint32_t len, size = line_size();
    if (!size || plat_load("finalearth2.sav", &len)) { printf("%s: not a line\n", stories[s].link); bad++; continue; }
    story_new_city((s + 1) % nstories, NULL);   /* something else in between */
    /* every other city: an older version's file of its own, taken into the line */
    bool older = s % 2 == 1;
    if (older) {
      np_save_reader r;
      np_save_open(FE_SAVES, "finalearth2.sav", &r, &len);
      np_save_next(&r, buf, len);
      np_save_remove(FE_SAVES, "finalearth2.sav");
      plat_save("finalearth2.sav", buf, len);
    }
    if (!load_game()) { printf("%s: load failed\n", stories[s].link); bad++; continue; }
    unsigned long after = city_sum();
    bool in_line = line_size() == size && !plat_load("finalearth2.sav", &len);
    printf("%-26s save %5u bytes, citizens %3d permanents %3d: %s%s\n", stories[s].link, (unsigned)size, ncits,
           perm_count(), before == after && food == city.materials.m[M_FOOD] && in_line ? "same city" : "DIFFERENT",
           older ? " (an older file)" : "");
    if (before != after || !in_line) bad++;
    for (int t = 0; t < 1000; t++) sim_tick(1.0f);
  }
  /* a full storage: no save, the one there kept */
  bool saved = save_game();
  unsigned long kept = city_sum();
  for (int t = 0; t < 300; t++) sim_tick(1.0f);
  host_storage_full = true;
  saved = saved && !save_game();
  host_storage_full = false;
  if (!saved || !load_game() || city_sum() != kept) printf("full storage: the save there lost\n"), bad++;
  /* a broken line: no city, a new game */
  uint32_t len, n;
  np_save_reader r;
  np_save_open(FE_SAVES, "finalearth2.sav", &r, &len);
  np_save_next(&r, buf, len);
  buf[len / 2] ^= 0x55;
  if (!np_save_write(FE_SAVES, "finalearth2.sav", buf, len) || load_game()) printf("a broken save loaded\n"), bad++;
  /* deleted: line and file */
  plat_save("finalearth2.sav", buf, len);
  save_delete();
  if (save_exists() || plat_load("finalearth2.sav", &n) || plat_load(FE_SAVES, &n)) printf("not deleted\n"), bad++;
  printf("%s\n", bad ? "FAIL" : "all good");
  return bad != 0;
}
