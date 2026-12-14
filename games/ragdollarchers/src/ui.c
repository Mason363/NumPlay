/* Ragdoll Archers UI, in the original's own style: one menu screen over the live scene (tabs, control area,
 * upgrades, arrow cards), its Settings panel (pause), the apple tip, and the frame loop. */
#include <stdio.h>
#include <string.h>
#include "arrows.h"
#include "data.h"
#include "draw.h"
#include "game.h"
#include "gfx.h"
#include "plat.h"
#include "res.h"
#include "save.h"
#include "ui.h"

enum { SCR_MENU = 0, SCR_PLAY, SCR_SETTINGS, SCR_RESET, SCR_TIP, SCR_CONFIRM_MENU, SCR_HOWTO, SCR_CREDITS };
enum { R_TABS = 0, R_CONTROL, R_MIDDLE, R_ARROWS, R_GEAR };
enum { TAB_SOLO = 0, TAB_PVP, TAB_TWO };

/* The upgrades as the menu lists them: Armor, Health, Lives (red), Stamina, Stamina Refresh (blue), Pull Speed,
 * Damage, Arrow Slots (orange) */
static const uint8_t UP_ORDER[UP_COUNT] = { UP_ARMOR, UP_HEALTH, UP_LIVES, UP_STAMINA, UP_STAM_REF, UP_PULL, UP_DAMAGE, UP_SLOTS };
static const color_t UP_COL[UP_COUNT] = { C_RED, C_RED, C_RED, C_BLUE, C_BLUE, C_ORANGE, C_ORANGE, C_ORANGE };
static const char *const ARENAS[5] = { "OPEN ARENA", "WINDMILL", "BAMBOO", "PHYSICS TOWER", "BOSS" };

/* Menu geometry */
#define PANEL_X 3
#define PANEL_Y 20
#define PANEL_W 100
#define PANEL_H 204
#define MID_X 106
#define ROW_Y0 30
#define ROW_H 22
#define BTN_W 36
#define BTN_H 17
#define CARD_X 248
#define CARD_W 68
#define CARD_H 28
#define CARD_PITCH 30
#define CARD_Y0 20
#define CARDS_SHOWN 7
#define GEAR_X MID_X
#define GEAR_Y 208

/* Settings panel geometry */
#define SP_X 36
#define SP_Y 30
#define SP_W 248
#define SP_H 150

static Progress prog;
static int screen, from_screen;
static int tab, region, mid_sel, arrow_sel, arrow_top, edit_slot;
static int set_sel;      /* Settings item, below */
static int reset_sel;    /* 0 cancel, 1 confirm */
static int last_score;   /* last solo run score kept on menu after death */
static bool new_arrows;  /* the last run unlocked some */
static uint32_t prev_keys, last_ms, acc_ms;
/* the world's own edges, kept between its steps; keys held on entering play wait for their release */
static uint32_t world_prev, world_mask;
static int last_screen;
static bool dirty;

enum { S_SHAKING = 0, S_CRUELTY, S_SQUARE, S_BLOOD, S_DOTS, S_MENU, S_CONTINUE, S_HOWTO, S_CREDITS, S_RESET, S_COUNT };

static bool pressed(uint32_t keys, uint32_t bit) { return (keys & bit) && !(prev_keys & bit); }

static bool coop_chosen(void) { return prog.two_coop != 0; }

static int two_rows(void) { return coop_chosen() ? 2 : 6; }

static void focus_box(int x, int y, int w, int h, int r) {
  gfx_rrect_outline(x - 2, y - 2, w + 4, h + 4, r + 2, 1, C_WHITE, 256);
}

static int fit_font(int font, const char *s, int w) {
  while (font > F8 && text_w(font, s) > w) font--;
  return font;
}

/* ------------------------------------------------------------------ Menu */
static void draw_tabs(void) {
  static const char *const T[3] = { "1 PLAYER", "PVP", "2 PLAYERS" };
  int sep = 1, gap = 7;
  int total = 2 * (sep + 2 * gap);
  for (int i = 0; i < 3; i++) total += text_w(F10, T[i]);
  int x = 160 - total / 2, y = 6;
  for (int i = 0; i < 3; i++) {
    int w = text_w(F10, T[i]);
    text(F10, x, y, T[i], C_WHITE);
    if (i == tab) gfx_fill(x, y + text_h(F10) + 2, w, 1, C_WHITE);
    if (i == tab && region == R_TABS) focus_box(x, y, w, text_h(F10) + 3, 2);
    x += w + gap;
    if (i < 2) {
      gfx_fill(x, y - 1, 1, text_h(F10) + 2, C_WHITE);
      x += sep + gap;
    }
  }
}

static void draw_control_area(void) {
  gfx_fill_alpha(PANEL_X, PANEL_Y, PANEL_W, PANEL_H, 0x0000, 30);
  int cx = PANEL_X + PANEL_W / 2;
  int f = fit_font(F15, "CONTROL AREA", PANEL_W - 8);
  text_c(f, cx, PANEL_Y + 12, "CONTROL AREA", C_WHITE);
  int y = PANEL_Y + 34, lh = text_h(F8) + 3;
  if (tab == TAB_TWO && !coop_chosen()) {
    text_c(F8, cx, y, "P1: XNT LN", C_WHITE);
    text_c(F8, cx, y + lh, "SQUARE SHOOTS", C_WHITE);
    text_c(F8, cx, y + 2 * lh, "SHIFT JUMPS", C_ORANGE);
    text_c(F8, cx, y + 3 * lh + 2, "P2: ARROWS, OK", C_WHITE);
    text_c(F8, cx, y + 4 * lh + 2, "0 JUMPS", C_ORANGE);
  } else if (tab == TAB_TWO && coop_chosen()) {
    text_c(F8, cx, y, "TOP: XNT LN", C_WHITE);
    text_c(F8, cx, y + lh, "SQUARE SHOOTS", C_WHITE);
    text_c(F8, cx, y + 2 * lh + 2, "BOT: ARROWS", C_WHITE);
    text_c(F8, cx, y + 3 * lh + 2, "OK SHOOTS", C_WHITE);
  } else {
    text(F8, PANEL_X + 6, y, "HOLD OK", C_WHITE);
    text(F8, PANEL_X + 6, y + lh, "AND RELEASE", C_WHITE);
    text_r(F8, PANEL_X + PANEL_W - 6, y + 2 * lh + 2, "SHOOTING", C_WHITE);
    text_r(F8, PANEL_X + PANEL_W - 6, y + 3 * lh + 2, "REQUIRES", C_WHITE);
    text_r(F8, PANEL_X + PANEL_W - 6, y + 4 * lh + 2, "STAMINA", C_BLUE);
  }
  if (region == R_CONTROL) gfx_rrect_outline(PANEL_X, PANEL_Y, PANEL_W, PANEL_H, 6, 1, C_WHITE, 256);
}

static void price_button(int x, int y, int price, bool focus) {
  gfx_rrect(x, y, BTN_W, BTN_H, 2, C_LIGHT, 256);
  if (price < 0) {
    text_c(F10, x + BTN_W / 2, y + (BTN_H - text_h(F10)) / 2, "MAX", C_INK);
  } else {
    char b[8];
    snprintf(b, sizeof b, "%d", price);
    int f = fit_font(F12, b, BTN_W - 15);
    int w = 11 + 2 + text_w(f, b);
    int x0 = x + (BTN_W - w) / 2;
    draw_pic(PIC_SKULL_DARK, x0, y + (BTN_H - 11) / 2);
    text(f, x0 + 13, y + (BTN_H - text_h(f)) / 2, b, C_INK);
  }
  if (focus) focus_box(x, y, BTN_W, BTN_H, 2);
}

static void light_button(int x, int y, int w, int h, const char *s, color_t fill, bool focus) {
  gfx_rrect(x, y, w, h, 2, fill, 256);
  int f = fit_font(F10, s, w - 6);
  text_c(f, x + w / 2, y + (h - text_h(f)) / 2, s, C_INK);
  if (focus) focus_box(x, y, w, h, 2);
}

static void draw_middle(void) {
  if (tab == TAB_SOLO) {
    for (int i = 0; i < UP_COUNT; i++) {
      int st = UP_ORDER[i];
      int lvl = game_get_upgrade_level(&prog, st);
      int y = ROW_Y0 + i * ROW_H;
      price_button(MID_X + 2, y, up_price(st, lvl + 1), region == R_MIDDLE && mid_sel == i);
      char b[24];
      snprintf(b, sizeof b, "%s +%d", up_name(st), lvl);
      int f = fit_font(F12, b, CARD_X - (MID_X + BTN_W + 7) - 3);
      text(f, MID_X + BTN_W + 7, y + (BTN_H - text_h(f)) / 2, b, UP_COL[i]);
    }
    return;
  }
  int w = CARD_X - MID_X - 12;
  if (tab == TAB_PVP) {
    text(F10, MID_X + 2, ROW_Y0, "VS CPU, FIRST TO 5", C_MUTED);
    for (int i = 0; i < 5; i++) {
      int y = ROW_Y0 + (i + 1) * ROW_H;
      light_button(MID_X + 2, y, w, BTN_H, ARENAS[i], prog.pvp_mode == i ? C_SELECTED : C_LIGHT,
                   region == R_MIDDLE && mid_sel == i);
    }
    return;
  }
  light_button(MID_X + 2, ROW_Y0, w, BTN_H, coop_chosen() ? "CO-OP" : "VERSUS", C_ORANGE,
               region == R_MIDDLE && mid_sel == 0);
  if (coop_chosen()) {
    text(F10, MID_X + 2, ROW_Y0 + ROW_H + 4, "ONE TOWER, TWO ARCHERS", C_MUTED);
    light_button(MID_X + 2, ROW_Y0 + 2 * ROW_H, w, BTN_H, "PLAY", C_LIGHT, region == R_MIDDLE && mid_sel == 1);
    return;
  }
  for (int i = 0; i < 5; i++) {
    int y = ROW_Y0 + (i + 1) * ROW_H;
    light_button(MID_X + 2, y, w, BTN_H, ARENAS[i], prog.pvp_mode == i ? C_SELECTED : C_LIGHT,
                 region == R_MIDDLE && mid_sel == i + 1);
  }
}

static void draw_arrow_cards(void) {
  int slots = (int)up_value(UP_SLOTS, prog.up_slots);
  for (int k = 0; k < CARDS_SHOWN + 1; k++) {
    int id = arrow_top + k;
    if (id >= ARROW_COUNT) break;
    int y = CARD_Y0 + k * CARD_PITCH;
    if (y > 226) break;
    bool open = game_arrow_unlocked(&prog, id);
    int slot = -1;
    for (int s = 0; s < slots; s++)
      if (prog.equipped[s] == id) slot = s;
    color_t fill = slot >= 0 ? C_SELECTED : open ? C_LIGHT : C_LOCKED;
    gfx_rrect(CARD_X, y, CARD_W, CARD_H, 2, fill, 256);
    const char *nm = ARROW_SPECS[id].name;
    text_r(fit_font(F10, nm, CARD_W - 6), CARD_X + CARD_W - 3, y + 3, nm, C_INK);
    Pic pi;
    res_pic_info(PIC_ARC_0 + id, &pi);
    float sc = pi.w > CARD_W - 2 ? (float)(CARD_W - 2) / (float)pi.w : 1.0f;
    float left = (float)CARD_X + ((float)CARD_W - (float)pi.w * sc) * 0.5f;
    draw_pic_at(PIC_ARC_0 + id, left + (float)pi.px4 * 0.25f * sc, (float)(y + CARD_H - 6), sc, 0.0f, 1.0f, false);
    if (!open) {
      char b[6];
      snprintf(b, sizeof b, "%d", ARROW_SPECS[id].threshold);
      draw_pic(PIC_LOCK_DARK, CARD_X + 3, y + 11);
      text(F8, CARD_X + 14, y + 13, b, C_INK);
    } else if (slot >= 0 && slots > 1) {
      char b[4];
      snprintf(b, sizeof b, "%d", slot + 1);
      text(F10, CARD_X + 4, y + 3, b, C_INK);
    }
    if (region == R_ARROWS && arrow_sel == id) focus_box(CARD_X, y, CARD_W, CARD_H, 2);
  }
}

static void draw_pvp_stats(void) {
  /* PlayerStats.PvP: the same for both archers */
  static const char *const L[5] = { "HEALTH 250", "STAMINA 100", "DAMAGE 25", "ARMOR 2", "PULL SPEED 5" };
  static const color_t C[5] = { C_RED, C_BLUE, C_ORANGE, C_RED, C_ORANGE };
  text(F10, CARD_X, ROW_Y0, "BOTH ARCHERS", C_MUTED);
  for (int i = 0; i < 5; i++) text(F10, CARD_X, ROW_Y0 + 16 + i * 14, L[i], C[i]);
  char b[24];
  snprintf(b, sizeof b, "P1 %d  P2 %d", prog.pvp_wins1, prog.pvp_wins2);
  text(F10, CARD_X, ROW_Y0 + 100, "WINS", C_MUTED);
  text(F10, CARD_X, ROW_Y0 + 114, b, C_WHITE);
}

static void draw_coop_stats(void) {
  int hp = (int)(up_value(UP_HEALTH, prog.up_health) + 0.5f);
  int st = (int)(up_value(UP_STAMINA, prog.up_stamina) + 0.5f);
  int dm = (int)(up_value(UP_DAMAGE, prog.up_damage) + 0.5f);
  int ps = (int)(up_value(UP_PULL, prog.up_pull) + 0.5f);
  char b[4][20];
  snprintf(b[0], sizeof b[0], "HEALTH %d", hp);
  snprintf(b[1], sizeof b[1], "STAMINA %d", st);
  snprintf(b[2], sizeof b[2], "DAMAGE %d", dm);
  snprintf(b[3], sizeof b[3], "PULL SPEED %d", ps);
  static const color_t C[4] = { C_RED, C_BLUE, C_ORANGE, C_ORANGE };
  text(F10, CARD_X, ROW_Y0, "CO-OP ARCHERS", C_MUTED);
  for (int i = 0; i < 4; i++) text(F10, CARD_X, ROW_Y0 + 16 + i * 14, b[i], C[i]);
  if (prog.up_armor > 0) {
    char ab[16];
    snprintf(ab, sizeof ab, "ARMOR %u", (unsigned)prog.up_armor);
    text(F10, CARD_X, ROW_Y0 + 16 + 4 * 14, ab, C_RED);
  }
  text(F8, CARD_X, ROW_Y0 + 92, "HOLD THE TOWER", C_WHITE);
  text(F8, CARD_X, ROW_Y0 + 104, "TOGETHER", C_WHITE);
}

static void draw_gear(void) {
  gfx_rrect(GEAR_X + 2, GEAR_Y, 20, 16, 2, C_LIGHT, 256);
  draw_pic(PIC_GEAR_DARK, GEAR_X + 2 + 10 - 6, GEAR_Y + 2);
  if (region == R_GEAR) focus_box(GEAR_X + 2, GEAR_Y, 20, 16, 2);
}

static void draw_menu_bg(bool show_keys) {
  draw_world(HUD_TOWER);
  draw_control_area();
  draw_middle();
  if (tab == TAB_SOLO) draw_arrow_cards();
  else if (tab == TAB_TWO && coop_chosen()) draw_coop_stats();
  else draw_pvp_stats();
  draw_gear();
  if (new_arrows && tab == TAB_SOLO) text(F8, GEAR_X + 28, GEAR_Y + 5, "NEW ARROWS UNLOCKED", C_ORANGE);
  /* Top bar: skulls, tabs, score */
  char buf[24];
  draw_pic(PIC_SKULL, 6, 4);
  snprintf(buf, sizeof buf, "%lu", (unsigned long)prog.skulls);
  text(F12, 21, 6, buf, C_WHITE);
  draw_tabs();
  snprintf(buf, sizeof buf, "SCORE %d/%u", last_score, prog.high_score);
  text_r(F10, SCREEN_W - 4, 6, buf, C_WHITE);
  if (!show_keys) return;
  const char *k = "ARROWS MOVE  OK PLAY  BACK SETTINGS  HOME QUIT";
  if (region == R_MIDDLE && tab == TAB_SOLO) k = "ARROWS MOVE  OK BUY  BACK SETTINGS  HOME QUIT";
  else if (region == R_MIDDLE) k = "ARROWS MOVE  OK PICK AND PLAY  HOME QUIT";
  else if (region == R_ARROWS) k = "ARROWS MOVE  OK EQUIP  BACK SETTINGS  HOME QUIT";
  else if (region == R_TABS) k = "LEFT RIGHT MODE  DOWN MOVE  OK PLAY  HOME QUIT";
  else if (region == R_GEAR) k = "ARROWS MOVE  OK SETTINGS  HOME QUIT";
  key_line(k);
}

static void draw_menu(void) { draw_menu_bg(true); }

/* ------------------------------------------------------------------ Panels */
static void panel_at(int x, int w) {
  gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, 0x0000, 128);
  gfx_rrect(x, SP_Y, w, SP_H, 7, C_BG, 256);
  draw_pic(PIC_CLOSE, x + w - 20, SP_Y + 7);
}

static void panel(void) { panel_at(SP_X, SP_W); }

static void toggle(int x, int y, const char *label, bool on, bool focus) {
  text(F10, x, y, label, C_WHITE);
  int tx = x + 62, ty = y - 2;
  gfx_rrect(tx, ty + 2, 22, 9, 4, 0x2945, 256);
  gfx_circle(on ? tx + 17 : tx + 5, ty + 6, 6, on ? C_ORANGE : 0x8C51, 256);
  if (focus) focus_box(x, ty, 84, 12, 3);
}

static void draw_settings(void) {
  if (from_screen == SCR_MENU) draw_menu_bg(false);
  else draw_world(HUD_TOWER | HUD_TOP);
  panel();
  text_c(F15, SP_X + SP_W / 2, SP_Y + 10, "SETTINGS", C_WHITE);
  int lx = SP_X + 22, rx = SP_X + 130, y = SP_Y + 38;
  toggle(lx, y, "SHAKING", setting_on(&prog, SET_SHAKING), set_sel == S_SHAKING);
  toggle(rx, y, "CRUELTY", setting_on(&prog, SET_CRUELTY), set_sel == S_CRUELTY);
  toggle(lx, y + 22, "SQUARE", setting_on(&prog, SET_SQUARE), set_sel == S_SQUARE);
  toggle(rx, y + 22, "BLOOD", setting_on(&prog, SET_BLOOD), set_sel == S_BLOOD);
  /* Blood Color dots */
  static const color_t DOT[BLOOD_COUNT] = { 0xE228, 0xFDE9, 0xAF09, 0x653F, 0xC618 };
  int dy = y + 48;
  text(F10, lx, dy - 3, "BLOOD COLOR", C_WHITE);
  for (int i = 0; i < BLOOD_COUNT; i++) {
    int cx = rx + 6 + i * 17;
    gfx_circle(cx, dy, 6, DOT[i], 256);
    gfx_circle(cx, dy, 4, gfx_mix(DOT[i], 0x0000, 18), 256);
    if (prog.blood_color == i) gfx_circle(cx, dy, 3, DOT[i], 256);
  }
  if (set_sel == S_DOTS) focus_box(rx, dy - 6, 4 * 17 + 12, 12, 6);
  int by = SP_Y + SP_H - 30;
  light_button(SP_X + 34, by, 70, 18, "MENU", C_LIGHT, set_sel == S_MENU);
  light_button(SP_X + SP_W - 104, by, 70, 18, "CONTINUE", C_LIGHT, set_sel == S_CONTINUE);
  /* Bottom utility row under the panel: How to play, Credits, Reset */
  int ryp = SP_Y + SP_H + 10;
  int bw = 78, gap = 7;
  int x0 = 160 - (3 * bw + 2 * gap) / 2;
  static const char *const ULAB[3] = { "HOW TO PLAY", "CREDITS", "RESET" };
  static const int USEL[3] = { S_HOWTO, S_CREDITS, S_RESET };
  for (int i = 0; i < 3; i++) {
    int bx = x0 + i * (bw + gap);
    gfx_rrect(bx, ryp, bw, 20, 2, 0x4A49, 256);
    text_c(fit_font(F10, ULAB[i], bw - 6), bx + bw / 2, ryp + (20 - text_h(F8)) / 2, ULAB[i], C_WHITE);
    if (set_sel == USEL[i]) focus_box(bx, ryp, bw, 20, 2);
  }
  key_line(set_sel == S_DOTS ? "LEFT RIGHT COLOR  BACK CONTINUE  HOME QUIT"
                             : "ARROWS MOVE  OK SET  BACK CONTINUE  HOME QUIT");
}

static void draw_confirm_menu(void) {
  draw_world(HUD_TOWER | HUD_TOP);
  panel();
  text_c(F15, 160, SP_Y + 34, "QUIT THIS RUN?", C_WHITE);
  int by = SP_Y + SP_H - 38;
  light_button(SP_X + 34, by, 70, 18, "CANCEL", C_LIGHT, reset_sel == 0);
  light_button(SP_X + SP_W - 104, by, 70, 18, "QUIT", C_RED, reset_sel == 1);
  key_line("LEFT RIGHT CHOOSE  OK CONFIRM  BACK CANCEL");
}

static void draw_howto(void) {
  if (from_screen == SCR_MENU) draw_menu_bg(false);
  else draw_world(HUD_TOWER | HUD_TOP);
  panel_at(14, 292);
  text_c(F15, 160, SP_Y + 10, "HOW TO PLAY", C_WHITE);
  int lx = 26, y = SP_Y + 32, lh = 13;
  text(F8, lx, y, "1P: UP/DOWN AIM, HOLD OK SHOOT, SHIFT JUMP", C_WHITE); y += lh;
  text(F8, lx, y, "1 2 3 OR TOOLBOX SWITCHES EQUIPPED ARROWS", C_WHITE); y += lh;
  text(F8, lx, y, "2P VERSUS: P1 XNT/LN/SQUARE/SHIFT, P2 ARROWS/OK/0", C_ORANGE); y += lh;
  text(F8, lx, y, "2P CO-OP: TOP XNT/LN/SQUARE, BOT ARROWS/OK", C_ORANGE); y += lh + 4;
  text(F8, lx, y, "HIT APPLES FOR HEALTH, STAMINA AND LIVES", C_GREEN); y += lh;
  text(F8, lx, y, "EARN SKULLS TO UPGRADE AND UNLOCK 33 ARROWS", C_BLUE); y += lh;
  text(F8, lx, y, "BACK PAUSES  HOME SAVES AND QUITS", C_MUTED);
  key_line("OK OR BACK RETURN");
}

static void draw_credits(void) {
  if (from_screen == SCR_MENU) draw_menu_bg(false);
  else draw_world(HUD_TOWER | HUD_TOP);
  panel_at(14, 292);
  text_c(F15, 160, SP_Y + 12, "CREDITS", C_WHITE);
  text_c(F10, 160, SP_Y + 38, "INSPIRED BY RAGDOLL ARCHERS", C_WHITE);
  text_c(F10, 160, SP_Y + 52, "BY ERICETTO. NOT AFFILIATED.", C_WHITE);
  text_c(F8, 160, SP_Y + 74, "PICTURES AND DATA FROM RAGDOLL ARCHERS", C_MUTED);
  text_c(F8, 160, SP_Y + 88, "BONCEGRO FF 4F FONT BY SERGIY S. TKACHENKO", C_MUTED);
  text_c(F8, 160, SP_Y + 102, "PHYSICS BY BOX2D 2.3.1 (ERIN CATTO, ZLIB)", C_MUTED);
  text_c(F10, 160, SP_Y + 124, "MADE AS PART OF NUMPLAY", C_ORANGE);
  key_line("OK OR BACK RETURN");
}

static void draw_reset(void) {
  draw_world(HUD_TOWER | HUD_TOP);
  panel();
  text_c(F15, 160, SP_Y + 22, "ARE YOU SURE?", C_WHITE);
  text_c(F10, 160, SP_Y + 52, "YOUR CURRENT PROGRESS", C_WHITE);
  text_c(F10, 160, SP_Y + 66, "CANNOT BE RESTORED", C_RED);
  int by = SP_Y + SP_H - 34;
  light_button(SP_X + 34, by, 70, 18, "CANCEL", C_LIGHT, reset_sel == 0);
  light_button(SP_X + SP_W - 104, by, 70, 18, "RESET", C_RED, reset_sel == 1);
  key_line("LEFT RIGHT CHOOSE  OK CONFIRM  BACK CANCEL");
}

static void draw_tip(void) {
  draw_world(HUD_TOWER | HUD_TOP);
  panel_at(14, 292);
  int sp = text_w(F15, "H H") - 2 * text_w(F15, "H");
  int w1 = text_w(F15, "HIT") + sp, w2 = text_w(F15, "THE") + sp, w3 = text_w(F15, "APPLES");
  int x = 160 - (w1 + w2 + w3) / 2, y = SP_Y + 14;
  text(F15, x, y, "HIT", C_RED);
  text(F15, x + w1, y, "THE", C_YELLOW);
  text(F15, x + w1 + w2, y, "APPLES", C_GREEN);
  text_c(F10, 160, SP_Y + 38, "THE APPLES GIVE BONUSES", C_WHITE);
  static const uint8_t PICS[4] = { PIC_TIP_RED, PIC_TIP_YELLOW, PIC_TIP_ANGEL, PIC_TIP_GREEN };
  static const char *const L[4][3] = {
    { "+30 HEALTH", 0, 0 },
    { "+30 HEALTH", "+30 STAMINA", 0 },
    { "+90 HEALTH", "+90 STAMINA", "+1 LIFE" },
    { "+30 STAMINA", 0, 0 },
  };
  for (int i = 0; i < 4; i++) {
    int cx = 14 + 40 + i * 70;
    draw_pic_at(PICS[i], (float)cx, (float)(SP_Y + 72), 1.0f, 0.0f, 1.0f, false);
    for (int l = 0; l < 3 && L[i][l]; l++) {
      color_t c = L[i][l][4] == 'H' ? C_RED : L[i][l][4] == 'S' ? C_BLUE : C_ORANGE;
      text_c(F8, cx, SP_Y + 92 + l * 11, L[i][l], c);
    }
  }
  key_line("OK PLAY");
}

static void scene_cb(void *ctx) {
  (void)ctx;
  switch (screen) {
    case SCR_MENU: draw_menu(); break;
    case SCR_PLAY: draw_world(HUD_TOWER | HUD_TOP | HUD_KEYS); break;
    case SCR_SETTINGS: draw_settings(); break;
    case SCR_RESET: draw_reset(); break;
    case SCR_TIP: draw_tip(); break;
    case SCR_CONFIRM_MENU: draw_confirm_menu(); break;
    case SCR_HOWTO: draw_howto(); break;
    case SCR_CREDITS: draw_credits(); break;
    default: break;
  }
}

/* ------------------------------------------------------------------ Frame logic */
static void to_menu(void) {
  if (g.mode == MODE_SOLO) last_score = g.kills;
  save_write(&prog);
  game_start(MODE_MENU);
  screen = SCR_MENU;
  region = R_CONTROL;
}

static void play(void) {
  if (tab == TAB_SOLO) {
    game_start(MODE_SOLO);
    new_arrows = false;
    if (!prog.guide_seen) {
      prog.guide_seen = 1;
      save_write(&prog);
      screen = SCR_TIP;
      return;
    }
  } else if (tab == TAB_PVP) {
    prog.pvp_cpu = 1;
    game_start(MODE_PVP);
  } else if (coop_chosen()) {
    prog.coop_ai = 0;
    game_start(MODE_COOP);
  } else {
    prog.pvp_cpu = 0;
    game_start(MODE_PVP);
  }
  save_write(&prog);
  screen = SCR_PLAY;
}

static void arrows_scroll(void) {
  if (arrow_sel < arrow_top) arrow_top = arrow_sel;
  if (arrow_sel > arrow_top + CARDS_SHOWN - 2) arrow_top = arrow_sel - (CARDS_SHOWN - 2);
}

static void menu_keys(bool up, bool dn, bool lt, bool rt, bool ok) {
  int rows = tab == TAB_SOLO ? UP_COUNT : tab == TAB_PVP ? 5 : two_rows();
  switch (region) {
    case R_TABS:
      if (lt && tab > 0) { tab--; mid_sel = 0; }
      if (rt && tab < 2) { tab++; mid_sel = 0; }
      if (dn) region = R_MIDDLE;
      if (ok) play();
      break;
    case R_CONTROL:
      if (up) region = R_TABS;
      if (rt || dn) region = R_MIDDLE;
      if (ok) play();
      break;
    case R_MIDDLE:
      if (up) { if (mid_sel > 0) mid_sel--; else region = R_TABS; }
      if (dn) { if (mid_sel < rows - 1) mid_sel++; else region = R_GEAR; }
      if (lt) region = R_CONTROL;
      if (rt && tab == TAB_SOLO) region = R_ARROWS;
      if (ok) {
        if (tab == TAB_SOLO) {
          if (game_buy_upgrade(&prog, UP_ORDER[mid_sel])) {
            game_sync_upgrades();
            save_write(&prog);
          }
        } else if (tab == TAB_PVP) {
          prog.pvp_mode = (uint8_t)mid_sel;
          play();
        } else if (mid_sel == 0) {
          prog.two_coop ^= 1;
          save_write(&prog);
        } else {
          if (!coop_chosen()) prog.pvp_mode = (uint8_t)(mid_sel - 1);
          play();
        }
      }
      break;
    case R_ARROWS:
      if (up) { if (arrow_sel > 0) arrow_sel--; else region = R_TABS; }
      if (dn && arrow_sel < ARROW_COUNT - 1) arrow_sel++;
      if (lt) region = R_MIDDLE;
      arrows_scroll();
      if (ok && game_arrow_unlocked(&prog, arrow_sel)) {
        int slots = (int)up_value(UP_SLOTS, prog.up_slots);
        bool have = false;
        for (int s = 0; s < slots; s++)
          if (prog.equipped[s] == arrow_sel) have = true;
        if (!have) {
          if (edit_slot >= slots) edit_slot = 0;
          prog.equipped[edit_slot] = (uint8_t)arrow_sel;
          edit_slot = (edit_slot + 1) % slots;
          save_write(&prog);
        }
      }
      break;
    case R_GEAR:
      if (up) { region = R_MIDDLE; mid_sel = rows - 1; }
      if (lt) region = R_CONTROL;
      if (rt && tab == TAB_SOLO) region = R_ARROWS;
      if (ok) { from_screen = SCR_MENU; set_sel = S_SHAKING; screen = SCR_SETTINGS; }
      break;
  }
}

static void settings_keys(bool up, bool dn, bool lt, bool rt, bool ok, bool bk) {
  static const unsigned BIT[4] = { SET_SHAKING, SET_CRUELTY, SET_SQUARE, SET_BLOOD };
  if (bk) { screen = from_screen; return; }
  switch (set_sel) {
    case S_SHAKING: case S_CRUELTY: case S_SQUARE: case S_BLOOD:
      if (ok) { prog.off ^= (uint8_t)BIT[set_sel]; save_write(&prog); }
      else if (lt && (set_sel & 1)) set_sel--;
      else if (rt && !(set_sel & 1)) set_sel++;
      else if (up && set_sel >= 2) set_sel -= 2;
      else if (dn) set_sel = set_sel >= 2 ? S_DOTS : set_sel + 2;
      break;
    case S_DOTS:
      if (lt || rt) {
        prog.blood_color = (uint8_t)((prog.blood_color + (lt ? BLOOD_COUNT - 1 : 1)) % BLOOD_COUNT);
        save_write(&prog);
      }
      if (up) set_sel = S_BLOOD;
      if (dn) set_sel = S_CONTINUE;
      break;
    case S_MENU: case S_CONTINUE:
      if (lt) set_sel = S_MENU;
      if (rt) set_sel = S_CONTINUE;
      if (up) set_sel = S_DOTS;
      if (dn) set_sel = (set_sel == S_MENU) ? S_HOWTO : S_CREDITS;
      if (ok) {
        if (set_sel == S_MENU && from_screen == SCR_PLAY) {
          reset_sel = 0;
          screen = SCR_CONFIRM_MENU;
        } else {
          screen = from_screen;
        }
      }
      break;
    case S_HOWTO: case S_CREDITS: case S_RESET:
      if (lt && set_sel > S_HOWTO) set_sel--;
      if (rt && set_sel < S_RESET) set_sel++;
      if (up) set_sel = (set_sel == S_HOWTO) ? S_MENU : S_CONTINUE;
      if (ok) {
        if (set_sel == S_HOWTO) screen = SCR_HOWTO;
        else if (set_sel == S_CREDITS) screen = SCR_CREDITS;
        else { reset_sel = 0; screen = SCR_RESET; }
      }
      break;
  }
}

void ui_init(uint16_t *strip, void *scratch) {
  gfx_buf = strip;
  save_scratch(scratch);
  save_load(&prog);
  game_init(&prog);
  game_start(MODE_MENU);
  screen = SCR_MENU;
  from_screen = SCR_MENU;
  tab = TAB_SOLO;
  region = R_CONTROL;
  mid_sel = arrow_sel = arrow_top = edit_slot = 0;
  set_sel = S_SHAKING;
  last_score = 0;
  new_arrows = false;
  prev_keys = world_prev = world_mask = 0;
  last_screen = screen;
  last_ms = plat_millis();
  acc_ms = 0;
  dirty = true;
}

bool ui_dirty(void) { return dirty; }

void ui_draw(void) {
  gfx_render(scene_cb, NULL, 0, SCREEN_H);
  dirty = false;
}

/* Steps the world at 60 Hz, at most 4 steps a frame */
static void run_world(uint32_t keys, uint32_t dt_ms) {
  world_mask &= keys;
  keys &= ~world_mask;
  acc_ms += dt_ms;
  int steps = 0;
  while (acc_ms >= 16 && steps < 4) {
    game_step(keys, world_prev);
    world_prev = keys; /* edges only count on the first step */
    acc_ms -= 16;
    steps++;
    dirty = true;
  }
  if (acc_ms > 64) acc_ms = 0;
}

bool ui_frame(uint32_t keys, uint32_t now_ms) {
  if (pressed(keys, KB_HOME)) {
    save_write(&prog);
    game_stop();
    return false;
  }
  uint32_t dt_ms = now_ms - last_ms;
  last_ms = now_ms;
  if (dt_ms > 100) dt_ms = 100;

  bool up = pressed(keys, KB_UP), dn = pressed(keys, KB_DOWN);
  bool lt = pressed(keys, KB_LEFT), rt = pressed(keys, KB_RIGHT);
  bool ok = pressed(keys, KB_OK), bk = pressed(keys, KB_BACK);
  bool any = up || dn || lt || rt || ok || bk;

  switch (screen) {
    case SCR_MENU:
      if (bk) { from_screen = SCR_MENU; set_sel = S_SHAKING; screen = SCR_SETTINGS; }
      else menu_keys(up, dn, lt, rt, ok);
      run_world(0, dt_ms);
      break;
    case SCR_PLAY: {
      if (bk) { from_screen = SCR_PLAY; set_sel = S_CONTINUE; screen = SCR_SETTINGS; break; }
      int best = prog.high_score;
      run_world(keys, dt_ms);
      if (prog.high_score > best) {
        for (int i = 0; i < ARROW_COUNT; i++)
          if (ARROW_SPECS[i].threshold > best && ARROW_SPECS[i].threshold <= prog.high_score) new_arrows = true;
      }
      if (g.over && g.over_t > 2.5f) to_menu();
      break;
    }
    case SCR_SETTINGS:
      settings_keys(up, dn, lt, rt, ok, bk);
      if (from_screen == SCR_MENU) run_world(0, dt_ms);
      break;
    case SCR_RESET:
      if (lt || rt) reset_sel ^= 1;
      if (bk || (ok && reset_sel == 0)) screen = SCR_SETTINGS;
      else if (ok) {
        save_fresh(&prog);
        save_write(&prog);
        new_arrows = false;
        arrow_sel = arrow_top = 0;
        to_menu();
        last_score = 0;
      }
      break;
    case SCR_CONFIRM_MENU:
      if (lt || rt) reset_sel ^= 1;
      if (bk || (ok && reset_sel == 0)) screen = SCR_SETTINGS;
      else if (ok) to_menu();
      break;
    case SCR_HOWTO:
    case SCR_CREDITS:
      if (ok || bk) screen = SCR_SETTINGS;
      break;
    case SCR_TIP:
      if (ok || bk) screen = SCR_PLAY;
      break;
  }
  if (any) dirty = true;
  if (screen == SCR_PLAY && last_screen != SCR_PLAY) world_mask = keys;
  last_screen = screen;
  prev_keys = keys;
  return true;
}
