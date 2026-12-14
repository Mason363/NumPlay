/* Lobby, Brawlers, modes, Brawl Box, help, pause, quit and results screens. */
#include <stdio.h>
#include <string.h>
#include "data.h"
#include "draw.h"
#include "game.h"
#include "gfx.h"
#include "plat.h"
#include "save.h"
#include "ui.h"

enum {
  SCR_LOBBY = 0,
  SCR_BRAWLERS,
  SCR_MODES,
  SCR_BOX,
  SCR_GUIDE,
  SCR_BATTLE,
  SCR_PAUSE,
  SCR_CONFIRM,
  SCR_POSTMATCH,
};

#define COL_BG     0x1273
#define COL_PANEL  0x19CE
#define COL_GOLD   0xFFE0
#define COL_WHITE  0xFFFF
#define COL_DARK   0x0841
#define COL_GREEN  0x3FE6
#define COL_RED    0xF945

static BSProfile prof;
static int screen, ret_screen, confirm_ret;
static int sel, confirm_sel, scroll, page;
static bool confirm_match; /* the quit dialog leaves a match, else the game */
static uint32_t prev_keys, latch, last_ms, acc_ms;
static bool dirty;
static BoxLoot loot;
static bool loot_shown;

static bool pressed(uint32_t k, uint32_t bit) { return (k & bit) && !(prev_keys & bit); }

static color_t rarity_col(uint8_t r) {
  static const color_t RC[5] = { 0x8E7F, 0x3FE6, 0x34BF, 0xB9DF, 0xFFE0 };
  return RC[r < 5 ? r : 0];
}

static bool unlocked(int i) { return (prof.unlocked_mask & (1u << i)) != 0; }

static void draw_header(const char *title) {
  gfx_fill(0, 0, SCREEN_W, 22, 0x0A2B);
  draw_bsfont_outline(1, 8, 4, title, COL_GOLD, COL_DARK);
  char buf[24];
  snprintf(buf, sizeof buf, "%d", save_total_trophies(&prof));
  draw_spr(SPR_TROPHY, 186, 11);
  draw_bsfont_outline(0, 196, 6, buf, COL_GOLD, COL_DARK);
  snprintf(buf, sizeof buf, "%u", (unsigned)prof.coins);
  draw_spr(SPR_COIN, 254, 11);
  draw_bsfont_outline(0, 264, 6, buf, COL_WHITE, COL_DARK);
}

static void draw_keybar(const char *s) {
  gfx_fill(0, SCREEN_H - 13, SCREEN_W, 13, COL_DARK);
  gfx_text_center(&np_font_small, SCREEN_W / 2, SCREEN_H - 2, s, 0xCE79, 256);
}

static void draw_button(int x, int y, int w, int h, int f, const char *s, bool focus, color_t bg) {
  gfx_rrect(x, y, w, h, 6, focus ? COL_GOLD : bg, 256);
  gfx_rrect_outline(x, y, w, h, 6, focus ? 2 : 1, focus ? COL_WHITE : 0x5FFF, 256);
  draw_bsfont_center(f, x + w / 2, y + (h - (f ? 14 : 10)) / 2 - 1, s, focus ? COL_DARK : COL_WHITE,
                     focus ? COL_GOLD : COL_DARK);
}

static void draw_lobby(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, 0x0B57);
  draw_spr(SPR_TITLE_BG, 0, 22);
  draw_header("BRAWL STARS");

  const BrawlerDef *bd = &BS_BRAWLERS[prof.sel_brawler];
  gfx_rrect(8, 28, 134, 62, 6, COL_PANEL, 225);
  gfx_rrect_outline(8, 28, 134, 62, 6, 2, rarity_col(bd->rarity), 256);
  draw_spr(SPR_PORTRAIT_0 + prof.sel_brawler, 14, 34);
  draw_bsfont_outline(0, 54, 34, bd->name, COL_WHITE, COL_DARK);
  char sb[32];
  snprintf(sb, sizeof sb, "POWER %u", prof.power[prof.sel_brawler]);
  draw_bsfont_outline(0, 54, 48, sb, COL_GREEN, COL_DARK);
  snprintf(sb, sizeof sb, "%u", prof.trophies[prof.sel_brawler]);
  draw_spr(SPR_TROPHY, 61, 69);
  draw_bsfont_outline(0, 71, 63, sb, COL_GOLD, COL_DARK);

  const MapDef *md = &BS_MAPS[prof.sel_mode];
  gfx_rrect(8, 96, 134, 40, 6, COL_PANEL, 225);
  gfx_rrect_outline(8, 96, 134, 40, 6, 1, 0x5FFF, 256);
  draw_spr(SPR_MODE_GEMGRAB + prof.sel_mode, 24, 116);
  draw_bsfont_outline(0, 42, 102, md->name, COL_GOLD, COL_DARK);
  gfx_text(&np_font_small, 42, 128, md->map_name, COL_WHITE, 256);

  draw_button(8, 144, 134, 34, 1, "PLAY", sel == 0, 0xFD20);
  char box[24];
  snprintf(box, sizeof box, "BOX %u/%d", (unsigned)(prof.tokens > 999 ? 999 : prof.tokens), BOX_TOKENS);
  const char *btn[4] = { "BRAWLERS", "MODES", box, "HELP" };
  for (int i = 0; i < 4; i++) draw_button(8 + i * 77, 186, 73, 32, 0, btn[i], sel == i + 1, COL_PANEL);
  if (prof.tokens >= BOX_TOKENS) gfx_circle(8 + 2 * 77 + 70, 188, 4, COL_RED, 256);
  draw_keybar("Arrows pick   OK go   Back quit");
}

static void draw_brawlers(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, COL_BG);
  draw_header("BRAWLERS");
  int cols = 4, vis_rows = 4;
  int sel_row = sel / cols;
  if (sel_row < scroll) scroll = sel_row;
  if (sel_row >= scroll + vis_rows) scroll = sel_row - vis_rows + 1;
  for (int r = 0; r < vis_rows; r++) {
    for (int c = 0; c < cols; c++) {
      int i = (scroll + r) * cols + c;
      if (i >= BRAWLER_COUNT) continue;
      int x = 8 + c * 44, y = 26 + r * 48;
      bool s = (sel == i);
      gfx_rrect(x, y, 40, 44, 4, s ? COL_GOLD : COL_PANEL, 256);
      draw_spr(SPR_PORTRAIT_0 + i, x + 3, y + 3);
      if (!unlocked(i)) gfx_fill_alpha(x + 3, y + 3, 34, 34, 0x0000, 170);
      gfx_rrect_outline(x, y, 40, 44, 4, s ? 2 : 1, s ? COL_WHITE : rarity_col(BS_BRAWLERS[i].rarity), 256);
      char t[8];
      snprintf(t, sizeof t, "%u", prof.power[i]);
      if (unlocked(i)) draw_bsfont_center(0, x + 20, y + 32, t, COL_WHITE, COL_DARK);
    }
  }
  if (scroll + vis_rows < (BRAWLER_COUNT + cols - 1) / cols) gfx_fill(88, 219, 16, 2, COL_GOLD);

  const BrawlerDef *bd = &BS_BRAWLERS[sel];
  gfx_rrect(188, 26, 124, 194, 6, COL_PANEL, 256);
  gfx_rrect_outline(188, 26, 124, 194, 6, 2, rarity_col(bd->rarity), 256);
  draw_spr(SPR_PORTRAIT_0 + sel, 233, 32);
  draw_bsfont_center(1, 250, 70, bd->name, COL_GOLD, COL_DARK);
  char buf[40];
  int pwr = prof.power[sel];
  float m = 1.0f + 0.05f * (float)(pwr - 1);
  snprintf(buf, sizeof buf, "HEALTH %d", (int)((float)bd->hp * m));
  gfx_text(&np_font_small, 198, 102, buf, COL_GREEN, 256);
  snprintf(buf, sizeof buf, "DAMAGE %d", (int)((float)bd->atk_dmg * m));
  gfx_text(&np_font_small, 198, 116, buf, 0xFD20, 256);
  snprintf(buf, sizeof buf, "POWER %d", pwr);
  gfx_text(&np_font_small, 198, 130, buf, COL_WHITE, 256);
  if (unlocked(sel)) {
    int need = 0, cost = game_upgrade_cost(&prof, sel, &need);
    draw_spr(SPR_PP, 205, 144);
    if (cost >= 0) {
      snprintf(buf, sizeof buf, "%u/%d", prof.pp[sel], need);
      int bw = 84, fill = prof.pp[sel] >= need ? bw : bw * prof.pp[sel] / need;
      gfx_rrect(214, 138, bw, 12, 3, 0x18C5, 256);
      if (fill > 0) gfx_rrect(214, 138, fill, 12, 3, prof.pp[sel] >= need ? COL_GREEN : 0xB81F, 256);
      gfx_text_center(&np_font_small, 214 + bw / 2, 148, buf, COL_WHITE, 256);
      bool can = prof.pp[sel] >= need && prof.coins >= (uint32_t)cost;
      snprintf(buf, sizeof buf, "UPGRADE %d", cost);
      gfx_rrect(196, 158, 108, 22, 5, can ? COL_GREEN : 0x3186, 256);
      draw_bsfont_center(0, 244, 163, buf, can ? COL_WHITE : 0xAD55, COL_DARK);
      draw_spr(SPR_COIN, 293, 169);
    } else {
      draw_bsfont_outline(0, 216, 140, "MAX", COL_GOLD, COL_DARK);
    }
    snprintf(buf, sizeof buf, "%u", prof.trophies[sel]);
    draw_spr(SPR_TROPHY, 205, 198);
    gfx_text(&np_font_small, 216, 203, buf, COL_GOLD, 256);
    if (prof.sel_brawler == sel) draw_bsfont_outline(0, 252, 197, "PICKED", COL_GREEN, COL_DARK);
  } else {
    int at = game_road_trophies(sel);
    if (at) snprintf(buf, sizeof buf, "TROPHY ROAD %d", at);
    else snprintf(buf, sizeof buf, "IN BRAWL BOXES");
    gfx_text_center(&np_font_small, 250, 170, "LOCKED", COL_RED, 256);
    gfx_text_center(&np_font_small, 250, 186, buf, COL_WHITE, 256);
  }
  draw_keybar(unlocked(sel) ? "OK pick   Shift upgrade   Back lobby" : "Arrows browse   Back lobby");
}

static void draw_modes(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, COL_BG);
  draw_header("GAME MODES");
  static const char *const DESC[MODE_COUNT] = {
    "Hold 10 gems until the countdown ends",
    "Last one standing of ten",
    "Score 2 goals",
    "Most stars when time runs out",
    "Break the enemy safe",
  };
  for (int i = 0; i < MODE_COUNT; i++) {
    int y = 27 + i * 38;
    bool s = (sel == i);
    gfx_rrect(12, y, SCREEN_W - 24, 35, 6, s ? COL_GOLD : COL_PANEL, 256);
    gfx_rrect_outline(12, y, SCREEN_W - 24, 35, 6, s ? 2 : 1, s ? COL_WHITE : 0x5FFF, 256);
    draw_spr(SPR_MODE_GEMGRAB + i, 30, y + 17);
    draw_bsfont_outline(0, 50, y + 4, BS_MAPS[i].name, s ? COL_DARK : COL_GOLD, s ? COL_GOLD : COL_DARK);
    gfx_text_right(&np_font_small, SCREEN_W - 20, y + 14, BS_MAPS[i].map_name, s ? COL_DARK : 0x9E7F, 256);
    gfx_text(&np_font_small, 50, y + 30, DESC[i], s ? COL_DARK : COL_WHITE, 256);
  }
  draw_keybar("Up Down pick   OK choose   Back lobby");
}

static void draw_box(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, COL_BG);
  draw_header("BRAWL BOX");
  gfx_rrect(24, 30, SCREEN_W - 48, 186, 8, COL_PANEL, 256);
  gfx_rrect_outline(24, 30, SCREEN_W - 48, 186, 8, 2, COL_GOLD, 256);
  draw_spr(SPR_BOX, 130, 38);
  char buf[48];
  if (loot_shown) {
    int y = 108;
    if (loot.brawler >= 0) {
      draw_spr(SPR_PORTRAIT_0 + loot.brawler, 143, y);
      snprintf(buf, sizeof buf, "NEW BRAWLER  %s", BS_BRAWLERS[loot.brawler].name);
      draw_bsfont_center(0, 160, y + 38, buf, COL_GOLD, COL_DARK);
      y += 54;
    }
    snprintf(buf, sizeof buf, "+%d", loot.coins);
    draw_spr(SPR_COIN, 112, y + 6);
    draw_bsfont_outline(1, 122, y - 1, buf, COL_WHITE, COL_DARK);
    if (loot.pp_brawler >= 0) {
      snprintf(buf, sizeof buf, "+%d", loot.pp);
      draw_spr(SPR_PP, 178, y + 6);
      draw_bsfont_outline(1, 188, y - 1, buf, 0xF81F, COL_DARK);
      if (loot.brawler < 0) gfx_text_center(&np_font_small, 200, y + 30, BS_BRAWLERS[loot.pp_brawler].name, COL_WHITE, 256);
    }
  } else {
    snprintf(buf, sizeof buf, "%u / %d TOKENS", (unsigned)prof.tokens, BOX_TOKENS);
    draw_bsfont_center(1, 160, 112, buf, COL_GOLD, COL_DARK);
    int bw = 200, fill = prof.tokens >= BOX_TOKENS ? bw : bw * (int)prof.tokens / BOX_TOKENS;
    gfx_rrect(60, 136, bw, 12, 4, 0x18C5, 256);
    if (fill > 0) gfx_rrect(60, 136, fill, 12, 4, 0x5FFF, 256);
    bool can = prof.tokens >= BOX_TOKENS;
    draw_button(100, 162, 120, 28, 0, can ? "OPEN" : "PLAY FOR TOKENS", can, 0x3186);
  }
  draw_keybar(loot_shown ? "OK continue   Back lobby" : "OK open   Back lobby");
}

static void draw_guide(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, COL_BG);
  draw_header(page == 0 ? "HOW TO PLAY" : "CREDITS");
  int y = 42;
  if (page == 0) {
    static const char *const K[6][2] = {
      { "Arrows", "move" },
      { "OK", "attack the nearest enemy" },
      { "Toolbox", "attack straight ahead" },
      { "Shift", "Super, when the bar is yellow" },
      { "Back", "pause" },
      { "Home", "save and leave" },
    };
    for (int i = 0; i < 6; i++) {
      gfx_text(&np_font_small, 20, y, K[i][0], COL_GOLD, 256);
      gfx_text(&np_font_small, 84, y, K[i][1], COL_WHITE, 256);
      y += 15;
    }
    y += 8;
    gfx_text(&np_font_small, 20, y, "Hide in bushes. Rest 3 s to heal.", 0x9E7F, 256); y += 15;
    gfx_text(&np_font_small, 20, y, "Hits charge your Super.", 0x9E7F, 256); y += 15;
    gfx_text(&np_font_small, 20, y, "Win trophies and tokens. 100 tokens open a box.", 0x9E7F, 256);
  } else {
    static const char *const C[] = {
      "Inspired by Brawl Stars by Supercell.",
      "Not affiliated with them.",
      "",
      "Pictures, models, maps and numbers from",
      "Brawl Stars by Supercell. Lilita One font by",
      "Juan Montoreano, SIL Open Font License 1.1.",
      "",
      "Made as part of NumPlay",
    };
    for (unsigned i = 0; i < sizeof C / sizeof C[0]; i++) {
      gfx_text_center(&np_font_small, 160, y + 6, C[i], i == 7 ? COL_GOLD : COL_WHITE, 256);
      y += 16;
    }
  }
  draw_keybar(page == 0 ? "OK credits   Back done" : "OK done   Back how to play");
}

static void draw_dim_battle(void) {
  draw_battle();
  gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H - 13, 0x0000, 150);
}

static void draw_pause(void) {
  draw_dim_battle();
  gfx_rrect(74, 46, 172, 140, 8, COL_PANEL, 256);
  gfx_rrect_outline(74, 46, 172, 140, 8, 2, COL_GOLD, 256);
  draw_bsfont_center(1, 160, 56, "PAUSED", COL_GOLD, COL_DARK);
  static const char *const OPT[3] = { "RESUME", "HOW TO PLAY", "QUIT MATCH" };
  for (int i = 0; i < 3; i++) draw_button(90, 84 + i * 32, 140, 26, 0, OPT[i], sel == i, 0x24DF);
  draw_keybar("Up Down pick   OK choose   Back resume");
}

static void draw_confirm(void) {
  if (confirm_match) draw_dim_battle();
  else {
    draw_lobby();
    gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H - 13, 0x0000, 150);
  }
  gfx_rrect(64, 70, 192, 96, 8, COL_PANEL, 256);
  gfx_rrect_outline(64, 70, 192, 96, 8, 2, COL_GOLD, 256);
  draw_bsfont_center(1, 160, 84, confirm_match ? "QUIT MATCH?" : "QUIT BRAWL STARS?", COL_WHITE, COL_DARK);
  draw_button(80, 124, 76, 28, 0, "YES", confirm_sel == 0, COL_RED);
  draw_button(164, 124, 76, 28, 0, "NO", confirm_sel == 1, 0x24DF);
  draw_keybar("Left Right pick   OK choose   Back no");
}

static void draw_postmatch(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, COL_BG);
  const char *title = bs.mode == MODE_SHOWDOWN ? (bs.player_won ? "VICTORY!" : "DEFEAT")
                                               : (bs.draw ? "DRAW" : (bs.player_won ? "VICTORY!" : "DEFEAT"));
  draw_header(title);
  gfx_rrect(32, 30, SCREEN_W - 64, 186, 8, COL_PANEL, 256);
  gfx_rrect_outline(32, 30, SCREEN_W - 64, 186, 8, 2, bs.player_won ? COL_GOLD : (bs.draw ? 0xAD55 : COL_RED), 256);
  draw_spr(SPR_PORTRAIT_0 + bs.f[0].brawler, 143, 38);
  draw_bsfont_center(1, 160, 76, BS_BRAWLERS[bs.f[0].brawler].name, COL_WHITE, COL_DARK);
  char buf[48];
  if (bs.mode == MODE_SHOWDOWN) snprintf(buf, sizeof buf, "RANK #%d   %d KO", bs.player_rank, bs.player_kos);
  else snprintf(buf, sizeof buf, "%s   %d KO", BS_MAPS[bs.mode].name, bs.player_kos);
  gfx_text_center(&np_font_small, 160, 106, buf, 0x5FFF, 256);

  snprintf(buf, sizeof buf, "%+d", bs.delta_trophies);
  draw_spr(SPR_TROPHY, 120, 126);
  draw_bsfont_outline(1, 132, 119, buf, bs.delta_trophies >= 0 ? COL_GOLD : COL_RED, COL_DARK);
  snprintf(buf, sizeof buf, "+%d", bs.earned_tokens);
  gfx_circle(186, 126, 6, 0x5FFF, 256);
  draw_bsfont_outline(1, 196, 119, buf, 0x5FFF, COL_DARK);
  gfx_text_center(&np_font_small, 160, 156, "TOKENS", 0x9E7F, 256);
  snprintf(buf, sizeof buf, "%u / %d", (unsigned)prof.tokens, BOX_TOKENS);
  gfx_text_center(&np_font_small, 160, 170, buf, COL_WHITE, 256);
  if (bs.road_unlock >= 0) {
    snprintf(buf, sizeof buf, "NEW BRAWLER  %s", BS_BRAWLERS[bs.road_unlock].name);
    draw_bsfont_center(0, 160, 186, buf, COL_GOLD, COL_DARK);
  }
  draw_keybar("OK play again   Back lobby");
}

static void render_all(void *ctx) {
  (void)ctx;
  switch (screen) {
    case SCR_LOBBY:     draw_lobby(); break;
    case SCR_BRAWLERS:  draw_brawlers(); break;
    case SCR_MODES:     draw_modes(); break;
    case SCR_BOX:       draw_box(); break;
    case SCR_GUIDE:     draw_guide(); break;
    case SCR_BATTLE:    draw_battle(); break;
    case SCR_PAUSE:     draw_pause(); break;
    case SCR_CONFIRM:   draw_confirm(); break;
    case SCR_POSTMATCH: draw_postmatch(); break;
  }
}

static color_t strip_buf[SCREEN_W * STRIP_H];

static void start_match(void) {
  game_start(&prof, prof.sel_mode, prof.sel_brawler);
  screen = SCR_BATTLE;
  acc_ms = 0;
  latch = 0;
}

static void open_guide(int back) {
  ret_screen = back;
  page = 0;
  screen = SCR_GUIDE;
}

static void ask_quit(bool match) {
  confirm_match = match;
  confirm_ret = screen;
  confirm_sel = 1;
  screen = SCR_CONFIRM;
}

void ui_init(void) {
  gfx_buf = strip_buf;
  save_read(&prof);
  screen = SCR_LOBBY;
  sel = 0; scroll = 0;
  loot_shown = false;
  prev_keys = plat_keys();
  latch = 0;
  last_ms = plat_millis();
  acc_ms = 0;
  dirty = true;
  if (!(prof.flags & BS_FLAG_GUIDE)) {
    prof.flags |= BS_FLAG_GUIDE;
    save_write(&prof);
    open_guide(SCR_LOBBY);
  }
}

bool ui_step(void) {
  if (dirty) {
    gfx_render(render_all, NULL, 0, SCREEN_H);
    dirty = false;
  }
  uint32_t now = plat_millis();
  uint32_t dt_ms = now - last_ms;
  if (dt_ms > 60) dt_ms = 60;
  last_ms = now;

  uint32_t keys = plat_keys();
  if (keys & KEY_HOME) {
    save_write(&prof);
    return false;
  }

  bool ok = pressed(keys, KEY_OK);
  bool bk = pressed(keys, KEY_BACK);
  bool up = pressed(keys, KEY_UP);
  bool dn = pressed(keys, KEY_DOWN);
  bool lt = pressed(keys, KEY_LEFT);
  bool rt = pressed(keys, KEY_RIGHT);
  bool sh = pressed(keys, KEY_SHIFT);

  switch (screen) {
    case SCR_LOBBY:
      if (up && sel > 0) { sel = 0; dirty = true; }
      else if (dn && sel == 0) { sel = 1; dirty = true; }
      else if (lt && sel > 1) { sel--; dirty = true; }
      else if (rt && sel < 4) { sel = sel == 0 ? 1 : sel + 1; dirty = true; }
      if (ok) {
        if (sel == 0) start_match();
        else if (sel == 1) { sel = prof.sel_brawler; scroll = 0; screen = SCR_BRAWLERS; }
        else if (sel == 2) { sel = prof.sel_mode; screen = SCR_MODES; }
        else if (sel == 3) { loot_shown = false; screen = SCR_BOX; }
        else open_guide(SCR_LOBBY);
        dirty = true;
      } else if (bk) { ask_quit(false); dirty = true; }
      plat_msleep(16);
      break;

    case SCR_BRAWLERS:
      if (lt && sel > 0) { sel--; dirty = true; }
      if (rt && sel < BRAWLER_COUNT - 1) { sel++; dirty = true; }
      if (up && sel >= 4) { sel -= 4; dirty = true; }
      if (dn && sel + 4 < BRAWLER_COUNT) { sel += 4; dirty = true; }
      if (sh && game_upgrade_brawler(&prof, sel)) { save_write(&prof); dirty = true; }
      if (ok && unlocked(sel)) {
        prof.sel_brawler = (uint8_t)sel;
        save_write(&prof);
        sel = 0; screen = SCR_LOBBY; dirty = true;
      }
      if (bk) { sel = 1; screen = SCR_LOBBY; dirty = true; }
      plat_msleep(16);
      break;

    case SCR_MODES:
      if (up) { sel = (sel + MODE_COUNT - 1) % MODE_COUNT; dirty = true; }
      if (dn) { sel = (sel + 1) % MODE_COUNT; dirty = true; }
      if (ok) {
        prof.sel_mode = (uint8_t)sel;
        save_write(&prof);
        sel = 0; screen = SCR_LOBBY; dirty = true;
      }
      if (bk) { sel = 2; screen = SCR_LOBBY; dirty = true; }
      plat_msleep(16);
      break;

    case SCR_BOX:
      if (ok) {
        if (loot_shown) loot_shown = false;
        else if (game_open_box(&prof, &loot)) { loot_shown = true; save_write(&prof); }
        dirty = true;
      }
      if (bk) { sel = 3; screen = SCR_LOBBY; dirty = true; }
      plat_msleep(16);
      break;

    case SCR_GUIDE:
      if (ok) {
        if (page == 0) page = 1;
        else screen = ret_screen;
        dirty = true;
      } else if (bk) {
        if (page == 1) page = 0;
        else screen = ret_screen;
        dirty = true;
      } else if ((lt && page == 1) || (rt && page == 0)) { page ^= 1; dirty = true; }
      plat_msleep(16);
      break;

    case SCR_BATTLE:
      if (bk) { sel = 0; screen = SCR_PAUSE; dirty = true; break; }
      latch |= keys & ~prev_keys; /* a tap shorter than a game tick still counts */
      acc_ms += dt_ms;
      {
        int steps = 0;
        while (acc_ms >= 16 && steps < 4) {
          game_step(keys, latch);
          latch = 0;
          acc_ms -= 16;
          steps++;
          dirty = true;
        }
      }
      if (bs.finished && bs.end_t >= 2.0f) { screen = SCR_POSTMATCH; dirty = true; }
      if (!dirty) plat_msleep(4);
      break;

    case SCR_PAUSE:
      if (bk) { screen = SCR_BATTLE; last_ms = plat_millis(); dirty = true; break; }
      if (up) { sel = (sel + 2) % 3; dirty = true; }
      if (dn) { sel = (sel + 1) % 3; dirty = true; }
      if (ok) {
        if (sel == 0) { screen = SCR_BATTLE; last_ms = plat_millis(); }
        else if (sel == 1) open_guide(SCR_PAUSE);
        else ask_quit(true);
        dirty = true;
      }
      plat_msleep(16);
      break;

    case SCR_CONFIRM:
      if (lt || rt) { confirm_sel ^= 1; dirty = true; }
      if (bk || (ok && confirm_sel == 1)) { screen = confirm_ret; dirty = true; }
      else if (ok) {
        if (!confirm_match) { save_write(&prof); return false; }
        save_write(&prof);
        sel = 0; screen = SCR_LOBBY; dirty = true;
      }
      plat_msleep(16);
      break;

    case SCR_POSTMATCH:
      if (ok) { start_match(); dirty = true; }
      else if (bk) { sel = 0; screen = SCR_LOBBY; dirty = true; }
      plat_msleep(16);
      break;
  }

  prev_keys = keys;
  return true;
}
