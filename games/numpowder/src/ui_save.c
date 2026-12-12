/* NumPowder: the save slots (the core's simsave) and the interface's choices (numpowder.cfg), each a line of a
 * Python script, numpowder_saves.py (games/common/np_saves.h): installing apps from the NumWorks website keeps
 * only Python scripts. A slot is written and read where it is (the storage is RAM); with no room for its line, it
 * is a file of its own (as an older version's), newer than its line. */
#include "ui.h"
#include <string.h>
#include "simsave.h"

static const char *const slot_files[NSLOTS + 1] = {"numpowder.sav", "numpowder1.sav", "numpowder2.sav",
                                                   "numpowder3.sav", "numpowder4.sav"};
#define CFG_NAME "numpowder.cfg"
#define SAVES "numpowder_saves.py"

/* ---------------------------------------------------------------- the interface's choices */
#define CFG_VERSION 1
enum { CF_HDISP_AUTO = 1, CF_PAUSED = 2 };   /* Dynamic Heat Display's range; the simulation paused */
typedef struct {
  uint8_t version, section, shape, slot;
  uint8_t heat, aheat, ngrav, water, air, gravity, edge, deco, gfield, debug, nfav, flags;   /* (flags: CF_*) */
  int16_t rx, ry, cx, cy;
  int32_t tool[2];
  uint32_t render_mode, display_mode, colour_mode;
  int32_t fav[NFAV];
} Config;

void config_save(void) {
  Config c;
  memset(&c, 0, sizeof c);
  c.version = CFG_VERSION, c.section = ui.section, c.shape = brush.shape, c.slot = ui.slot;
  c.heat = settings.heat, c.aheat = settings.ambient_heat, c.ngrav = settings.newtonian_gravity;
  c.water = settings.water_equalization, c.air = settings.air_mode, c.gravity = settings.gravity_mode;
  c.edge = settings.edge_mode, c.deco = ren.decorations, c.gfield = ren.grav_field, c.debug = ui.debug;
  c.rx = (int16_t)brush.rx, c.ry = (int16_t)brush.ry, c.cx = (int16_t)ui.cx, c.cy = (int16_t)ui.cy;
  c.tool[0] = ui.tool[0], c.tool[1] = ui.tool[1];
  c.render_mode = ren.render_mode, c.display_mode = ren.display_mode, c.colour_mode = ren.colour_mode;
  c.nfav = ui.nfav;
  c.flags = (uint8_t)((ren.hdisp_auto ? CF_HDISP_AUTO : 0) | (sys_pause ? CF_PAUSED : 0));
  for (int k = 0; k < ui.nfav; k++) c.fav[k] = ui.fav[k];
  np_save_write(SAVES, CFG_NAME, &c, sizeof c);
}

static bool tool_ok(int tool) {
  if (tool & TOOL_WALLS) return (tool & 0xFF) < UI_WALLCOUNT && !(tool & ~(TOOL_WALLS | 0xFF));
  if (tool & TOOL_SIMTOOLS) return (tool & 0xFF) < TOOL_COUNT && !(tool & ~(TOOL_SIMTOOLS | 0xFF));
  if (tool & TOOL_UI) return tool == TOOL_SAMPLE;
  return IsElementOrNone(TYP(tool)) && (TYP(tool) == PT_LIFE ? ID(tool) < NGOL : ID(tool) == 0);
}
static bool cfg_ok(const void *d, uint32_t len) { return len == sizeof(Config) && *(const uint8_t *)d == CFG_VERSION; }
void config_load(void) {
  Config c;
  if (np_save_load(SAVES, CFG_NAME, &c, sizeof c, cfg_ok) != (int32_t)sizeof c) return;
  ui.section = c.section < SC_TOTAL ? c.section : SC_POWDERS;
  brush.shape = c.shape < NUM_BRUSHES ? c.shape : BRUSH_CIRCLE;
  ui.slot = c.slot <= NSLOTS ? c.slot : 0;
  settings.heat = c.heat, settings.ambient_heat = c.aheat, settings.newtonian_gravity = c.ngrav;
  settings.water_equalization = c.water;
  settings.air_mode = c.air < NUM_AIRMODES ? c.air : AIR_ON;
  settings.gravity_mode = c.gravity < NUM_GRAVMODES ? c.gravity : GRAV_VERTICAL;
  settings.edge_mode = c.edge < NUM_EDGEMODES ? c.edge : EDGE_SOLID;
  ren.decorations = c.deco, ren.grav_field = c.gfield, ui.debug = c.debug;
  if (c.rx >= 0 && c.rx <= 50 && c.ry >= 0 && c.ry <= 50) brush.rx = c.rx, brush.ry = c.ry;
  if (c.cx >= 0 && c.cx < XRES && c.cy >= 0 && c.cy < YRES) ui.cx = c.cx, ui.cy = c.cy;
  for (int s = 0; s < 2; s++)
    if (tool_ok(c.tool[s])) ui.tool[s] = c.tool[s];
  render_apply(c.render_mode, c.display_mode, c.colour_mode);
  ren.hdisp_auto = (c.flags & CF_HDISP_AUTO) != 0;
  sys_pause = (c.flags & CF_PAUSED) != 0;   /* (paused or not, kept across Home and starting again) */
  ui.nfav = 0;
  for (int k = 0; k < c.nfav && k < NFAV; k++)
    if (tool_ok(c.fav[k])) ui.fav[ui.nfav++] = c.fav[k];
  sim_settings_changed();
}

/* ---------------------------------------------------------------- the slots */
static bool parts_stale = true;   /* (the slots' window's counts) */
bool slot_used(int slot, int *nparts) {
  uint32_t len;
  np_save_reader line;
  const uint8_t *d = plat_load(slot_files[slot], &len);   /* a file of its own: newer than its line */
  int n = d && len ? simsave_count(d, len) : -1;
  if (n < 0 && np_save_open(SAVES, slot_files[slot], &line, &len)) n = simsave_count_line(line, len);
  if (nparts) *nparts = n;
  return n >= 0;
}

int save_slot(int slot) {
  uint32_t n = simsave_size();
  if (!n) {
    config_save();
    ui_message("Saving isn't ready yet");
    return SAVE_UNAVAILABLE;
  }
  const char *name = slot_files[slot];
  bool ok = false;
  uint8_t *o = np_save_place(SAVES, name, n);
  parts_stale = true;
  if (o) {   /* its line */
    ok = simsave_write(o, n) == n;
    ok = np_save_placed(SAVES, name, o, n) && ok;
    if (!ok) np_save_remove(SAVES, name);   /* (never: a save not whole) */
  } else if ((o = plat_reserve(name, n)) != NULL) {   /* with no room for it, a file of its own */
    uint32_t w = simsave_write(o, n);
    if (w) plat_reserved(name, w), ok = true, np_save_drop_lines(SAVES, name);   /* (its line older now) */
    else plat_remove(name);
  }
  config_save();
  ui_message(ok ? (slot ? "Saved" : "Autosaved") : "No room to save: delete some files");
  return ok ? SAVE_OK : SAVE_NOROOM;
}

bool load_slot(int slot) {
  uint32_t len;
  np_save_reader line;
  const uint8_t *d = plat_load(slot_files[slot], &len);   /* a file of its own: newer than its line */
  bool there = d != NULL, ok = d && simsave_read(d, len);
  if (ok) np_save_take(SAVES, slot_files[slot]);   /* (an older version's file: into its line) */
  else if (np_save_open(SAVES, slot_files[slot], &line, &len)) there = true, ok = simsave_read_line(line, len);
  parts_stale = true;
  if (!there) {
    ui_message("Nothing saved there");
    return false;
  }
  if (!ok) {
    ui_message("That save couldn't be read");
    return false;
  }
  render_clear_accumulation();
  ui.slot = (uint8_t)slot;
  ui_message("Loaded");
  return true;
}

/* ---------------------------------------------------------------- the slots' window */
void saves_open(bool saving) {
  ui.saving = saving;
  ui.prev_mode = MODE_OPTIONS;
  ui.mode = MODE_SAVES;
}
static int slot_sel;
void saves_keys(void) {
  if (key_pressed(K_BACK)) {
    ui.mode = MODE_OPTIONS;
    return;
  }
  if (key_repeat(K_UP)) slot_sel = (slot_sel + NSLOTS) % (NSLOTS + 1);
  if (key_repeat(K_DOWN)) slot_sel = (slot_sel + 1) % (NSLOTS + 1);
  if (key_pressed(K_OK)) {
    ui.slot = (uint8_t)slot_sel;
    if (ui.saving) {
      if (slot_sel && slot_used(slot_sel, NULL)) {
        ui.prev_mode = MODE_SAVES;
        confirm_open(CONFIRM_OVERWRITE);
      } else {
        save_slot(slot_sel);
        ui.mode = MODE_SIM;
      }
    } else if (slot_used(slot_sel, NULL)) {
      ui.prev_mode = MODE_SAVES;
      confirm_open(CONFIRM_LOAD);
    } else {
      ui_message("Nothing saved there");
    }
  }
}
void saves_draw(Overlay *o) {
  static int parts[NSLOTS + 1];   /* (counted again only when a slot may have changed) */
  for (int s = 0; parts_stale && s <= NSLOTS; s++) slot_used(s, &parts[s]);
  parts_stale = false;
  int w = 200, h = 24 + (NSLOTS + 1) * 18 + 4, x = SIM_X + (SIM_W - w) / 2, y = (SIM_H - h) / 2;
  window_draw(o, x, y, w, h, ui.saving ? "Save the simulation" : "Load a simulation");
  for (int s = 0; s <= NSLOTS; s++) {
    int ry = y + 24 + s * 18;
    int nparts = parts[s];
    bool used = nparts >= 0;
    char t[40], info[24] = "empty";
    if (used) {
      fmt_int(info, nparts);
      strcat(info, nparts == 1 ? " particle" : " particles");
    }
    if (s) {
      strcpy(t, "Slot ");
      char d[4];
      fmt_int(d, s);
      strcat(t, d);
    } else {
      strcpy(t, "Autosave \bg(Home)");
    }
    ov_rect(o, x + 6, ry, w - 12, 16, 0xC8C8C8, 255);
    ov_text(o, x + 10, ry + 4, t, 0xFFFFFF, 255);
    ov_text(o, x + w - 10 - font_text_width(info), ry + 4, info, used ? 0x20D8FF : 0x808080, 255);
    if (s == slot_sel) ov_frame(o, x + 6, ry, w - 12, 16, 2, 0xFFFF00);
  }
}
