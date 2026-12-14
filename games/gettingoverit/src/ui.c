/* Getting Over It Title, Guide, Pause, Victory, and Auto-Save UI. */
#include <stdio.h>
#include <string.h>
#include "data.h"
#include "draw.h"
#include "game.h"
#include "gfx.h"
#include "plat.h"
#include "save.h"
#include "ui.h"

enum { SCR_TITLE = 0, SCR_PLAY, SCR_PAUSE, SCR_GUIDE, SCR_CREDITS, SCR_CONFIRM, SCR_WIN };
enum { CONF_NEW_CLIMB = 0, CONF_RESTART, CONF_QUIT };

static GoiSave sv;
static int screen, ret_screen, sel, conf_kind, conf_sel;
static bool want_quit;
static uint32_t prev_keys, last_ms, acc_ms, autosave_t;
static bool dirty;

static bool hit(uint32_t k, uint32_t b) { return (k & b) && !(prev_keys & b); }

static void persist(void) {
  game_to_save(&sv);
  save_write(&sv);
}

static void draw_title(void) {
  /* Original Getting Over It Splash Art (y=0..206) + matching dark ribbon footer (y=206..240) */
  gfx_fill(0, 204, SCREEN_W, SCREEN_H - 204, 0x1083);
  draw_spr(SPR_SPLASH, 0, 0);

  if (sv.best_ms > 0) {
    uint32_t s = sv.best_ms / 1000u;
    char buf[40];
    snprintf(buf, sizeof buf, "BEST %02u:%02u   WINS %u", (unsigned)(s / 60u), (unsigned)(s % 60u), (unsigned)sv.wins);
    gfx_rrect(76, 6, 168, 16, 4, 0x1082, 200);
    gfx_text_center(&np_font_small, 160, 18, buf, 0xFFE0, 256);
  }

  int n = sv.has_run ? 4 : 3;
  const char *lbl[4];
  if (sv.has_run) {
    lbl[0] = "CONTINUE"; lbl[1] = "NEW CLIMB"; lbl[2] = "GUIDE"; lbl[3] = "CREDITS";
  } else {
    lbl[0] = "PLAY"; lbl[1] = "HOW TO PLAY"; lbl[2] = "CREDITS"; lbl[3] = "";
  }
  int bw = (n == 4) ? 74 : 96, gap = 5;
  int total = n * bw + (n - 1) * gap;
  int sx = (SCREEN_W - total) / 2;
  for (int i = 0; i < n; i++) {
    int bx = sx + i * (bw + gap);
    bool s = (sel == i);
    gfx_rrect(bx, 211, bw, 22, 5, s ? 0xFFE0 : 0x2126, 256);
    gfx_rrect_outline(bx, 211, bw, 22, 5, 1, s ? 0xFFFF : 0xAD55, 256);
    gfx_text_center(&np_font_small, bx + bw / 2, 226, lbl[i], s ? 0x1082 : 0xFFFF, 256);
  }
}

static void draw_guide(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, 0x18C5);
  gfx_fill(0, 0, SCREEN_W, 24, 0x1082);
  gfx_text_center(&np_font_body, 160, 17, "HOW TO PLAY", 0xFFE0, 256);
  int y = 44;
  gfx_text(&np_font_body, 16, y, "Climbing Controls", 0xFFE0, 256); y += 18;
  gfx_text(&np_font_small, 16, y, "Left / Right", 0xFFE0, 256);
  gfx_text(&np_font_small, 102, y, "Swing hammer around the pot", 0xFFFF, 256); y += 16;
  gfx_text(&np_font_small, 16, y, "Up / Down", 0xFFE0, 256);
  gfx_text(&np_font_small, 102, y, "Extend or retract hammer reach", 0xFFFF, 256); y += 16;
  gfx_text(&np_font_small, 16, y, "Shift", 0xFFE0, 256);
  gfx_text(&np_font_small, 102, y, "Slow precision swing", 0xFFFF, 256); y += 22;
  gfx_text(&np_font_body, 16, y, "Tips", 0xFFE0, 256); y += 18;
  gfx_text(&np_font_small, 16, y, "Hook your hammer onto a ledge and swing down", 0xCE79, 256); y += 15;
  gfx_text(&np_font_small, 16, y, "to lever yourself up. Back pauses, Home quits.", 0xCE79, 256); y += 15;
  gfx_text(&np_font_small, 16, y, "Climb into space and navigate the 7 planets.", 0xCE79, 256);
  gfx_text_center(&np_font_small, 160, 232, "Press OK or Back to return", 0xFFE0, 256);
}

static void draw_credits(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, 0x18C5);
  gfx_fill(0, 0, SCREEN_W, 24, 0x1082);
  gfx_text_center(&np_font_body, 160, 17, "CREDITS", 0xFFE0, 256);
  gfx_text_center(&np_font_small, 160, 56, "Inspired by Griffpatch's Scratch Getting Over It,", 0xFFFF, 256);
  gfx_text_center(&np_font_small, 160, 72, "an homage to Getting Over It with Bennett Foddy.", 0xFFFF, 256);
  gfx_text_center(&np_font_small, 160, 92, "Not affiliated with Griffpatch or Bennett Foddy.", 0xCE79, 256);
  gfx_text_center(&np_font_small, 160, 122, "Mountain art and character sprites from Scratch", 0xCE79, 256);
  gfx_text_center(&np_font_small, 160, 138, "(CC BY-SA 2.0, see LICENSES).", 0xCE79, 256);
  gfx_text_center(&np_font_body, 160, 174, "Made as part of NumPlay", 0xFFE0, 256);
  gfx_text_center(&np_font_small, 160, 232, "Press OK or Back to return", 0xFFE0, 256);
}

static void draw_pause(void) {
  draw_world(false);
  gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, 0x0000, 150);
  gfx_rrect(72, 26, 176, 174, 7, 0x18C5, 256);
  gfx_rrect_outline(72, 26, 176, 174, 7, 2, 0xFFE0, 256);
  gfx_text_center(&np_font_body, 160, 46, "PAUSED", 0xFFE0, 256);
  static const char *const OPT[6] = { "RESUME", "HOW TO PLAY", "CREDITS", "RESTART CLIMB", "TITLE SCREEN", "QUIT GAME" };
  for (int i = 0; i < 6; i++) {
    int y = 56 + i * 22;
    bool s = (sel == i);
    gfx_rrect(88, y, 144, 18, 4, s ? 0xFFE0 : 0x2945, 256);
    gfx_text_center(&np_font_small, 160, y + 13, OPT[i], s ? 0x1082 : 0xFFFF, 256);
  }
  gfx_fill_alpha(0, 222, SCREEN_W, 18, 0x0000, 200);
  gfx_text_center(&np_font_small, 160, 235, "Arrows pick   OK select   Back resume", 0xFFFF, 256);
}

static void draw_confirm(void) {
  if (ret_screen == SCR_TITLE) draw_title();
  else draw_world(false);
  gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, 0x0000, 160);
  gfx_rrect(58, 76, 204, 88, 7, 0x18C5, 256);
  gfx_rrect_outline(58, 76, 204, 88, 7, 2, 0xFFE0, 256);
  const char *q = (conf_kind == CONF_QUIT) ? "Quit game?" : "Start a new climb?";
  gfx_text_center(&np_font_body, 160, 102, q, 0xFFFF, 256);
  static const char *const B[2] = { "CANCEL", "CONFIRM" };
  for (int i = 0; i < 2; i++) {
    int bx = (i == 0) ? 74 : 168;
    bool s = (conf_sel == i);
    gfx_rrect(bx, 126, 78, 22, 4, s ? (i == 1 ? 0xE228 : 0xFFE0) : 0x2945, 256);
    gfx_text_center(&np_font_small, bx + 39, 141, B[i], s ? 0x1082 : 0xFFFF, 256);
  }
  gfx_fill_alpha(0, 222, SCREEN_W, 18, 0x0000, 200);
  gfx_text_center(&np_font_small, 160, 235, "Arrows pick   OK confirm   Back cancel", 0xFFFF, 256);
}

static void draw_win(void) {
  draw_world(false);
  gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, 0x0000, 160);
  gfx_rrect(44, 48, 232, 144, 8, 0x18C5, 256);
  gfx_rrect_outline(44, 48, 232, 144, 8, 2, 0xFFE0, 256);
  gfx_text_center(&np_font_title, 160, 78, "YOU GOT OVER IT!", 0xFFE0, 256);
  uint32_t s = goi.run_ms / 1000u;
  char buf[48];
  snprintf(buf, sizeof buf, "TIME  %02u:%02u.%u   FALLS  %u",
           (unsigned)(s / 60u), (unsigned)(s % 60u), (unsigned)((goi.run_ms / 100u) % 10u), (unsigned)goi.falls);
  gfx_text_center(&np_font_small, 160, 114, buf, 0xFFFF, 256);
  gfx_text_center(&np_font_small, 160, 174, "OK new climb   Back title", 0xCE79, 256);
}

static void render_scene(void *ctx) {
  (void)ctx;
  switch (screen) {
    case SCR_TITLE:   draw_title(); break;
    case SCR_PLAY:    draw_world(true); break;
    case SCR_PAUSE:   draw_pause(); break;
    case SCR_GUIDE:   draw_guide(); break;
    case SCR_CREDITS: draw_credits(); break;
    case SCR_CONFIRM: draw_confirm(); break;
    case SCR_WIN:     draw_win(); break;
  }
}

void ui_init(uint16_t *strip_buf, void *scratch_buf) {
  gfx_buf = strip_buf;
  save_scratch(scratch_buf);
  save_load(&sv);
  game_new(&sv);
  screen = SCR_TITLE;
  sel = 0;
  conf_sel = 0;
  want_quit = false;
  prev_keys = 0;
  last_ms = 0;
  acc_ms = 0;
  autosave_t = 0;
  dirty = true;
}

bool ui_frame(uint32_t keys, uint32_t now_ms) {
  if (last_ms == 0) last_ms = now_ms;
  uint32_t dt = now_ms - last_ms;
  if (dt > 80) dt = 80;
  last_ms = now_ms;

  if (hit(keys, KB_HOME)) {
    if (screen == SCR_PLAY || screen == SCR_PAUSE) persist();
    else save_write(&sv);
    return false;
  }

  switch (screen) {
    case SCR_TITLE: {
      int n = sv.has_run ? 4 : 3;
      if (hit(keys, KB_LEFT) || hit(keys, KB_UP))    { sel = (sel + n - 1) % n; dirty = true; }
      if (hit(keys, KB_RIGHT) || hit(keys, KB_DOWN)) { sel = (sel + 1) % n; dirty = true; }
      if (hit(keys, KB_OK)) {
        if (sv.has_run) {
          if (sel == 0) { game_restore(&sv); screen = SCR_PLAY; acc_ms = 0; }
          else if (sel == 1) { ret_screen = SCR_TITLE; conf_kind = CONF_NEW_CLIMB; conf_sel = 0; screen = SCR_CONFIRM; }
          else if (sel == 2) { ret_screen = SCR_TITLE; screen = SCR_GUIDE; }
          else { ret_screen = SCR_TITLE; screen = SCR_CREDITS; }
        } else {
          if (sel == 0) { game_new(&sv); persist(); screen = SCR_PLAY; acc_ms = 0; }
          else if (sel == 1) { ret_screen = SCR_TITLE; screen = SCR_GUIDE; }
          else { ret_screen = SCR_TITLE; screen = SCR_CREDITS; }
        }
        dirty = true;
      }
      break;
    }

    case SCR_PLAY: {
      if (hit(keys, KB_BACK)) { persist(); sel = 0; screen = SCR_PAUSE; dirty = true; break; }
      acc_ms += dt;
      int steps = 0;
      uint32_t pk = prev_keys;
      while (acc_ms >= 16 && steps < 4) {
        game_step(keys, pk);
        pk = keys;
        acc_ms -= 16;
        steps++;
        dirty = true;
        if (goi.won) {
          persist();
          screen = SCR_WIN;
          break;
        }
      }
      if (steps > 0) {
        autosave_t++;
        if (autosave_t >= 60 * 20) { autosave_t = 0; persist(); }
      }
      break;
    }

    case SCR_PAUSE:
      if (hit(keys, KB_BACK)) { screen = SCR_PLAY; dirty = true; break; }
      if (hit(keys, KB_UP))   { sel = (sel + 5) % 6; dirty = true; }
      if (hit(keys, KB_DOWN)) { sel = (sel + 1) % 6; dirty = true; }
      if (hit(keys, KB_OK)) {
        if (sel == 0) screen = SCR_PLAY;
        else if (sel == 1) { ret_screen = SCR_PAUSE; screen = SCR_GUIDE; }
        else if (sel == 2) { ret_screen = SCR_PAUSE; screen = SCR_CREDITS; }
        else if (sel == 3) { ret_screen = SCR_PAUSE; conf_kind = CONF_RESTART; conf_sel = 0; screen = SCR_CONFIRM; }
        else if (sel == 4) { persist(); sel = 0; screen = SCR_TITLE; }
        else { ret_screen = SCR_PAUSE; conf_kind = CONF_QUIT; conf_sel = 0; screen = SCR_CONFIRM; }
        dirty = true;
      }
      break;

    case SCR_CONFIRM:
      if (hit(keys, KB_LEFT) || hit(keys, KB_RIGHT)) { conf_sel ^= 1; dirty = true; }
      if (hit(keys, KB_BACK) || (hit(keys, KB_OK) && conf_sel == 0)) {
        screen = ret_screen;
        dirty = true;
      } else if (hit(keys, KB_OK)) {
        if (conf_kind == CONF_QUIT) {
          persist();
          want_quit = true;
        } else {
          game_new(&sv);
          persist();
          screen = SCR_PLAY;
          acc_ms = 0;
          dirty = true;
        }
      }
      break;

    case SCR_GUIDE:
    case SCR_CREDITS:
      if (hit(keys, KB_OK) || hit(keys, KB_BACK)) { screen = ret_screen; dirty = true; }
      break;

    case SCR_WIN:
      if (hit(keys, KB_OK)) { game_new(&sv); persist(); screen = SCR_PLAY; acc_ms = 0; dirty = true; }
      if (hit(keys, KB_BACK)) { sel = 0; screen = SCR_TITLE; dirty = true; }
      break;
  }

  prev_keys = keys;
  return !want_quit;
}

bool ui_dirty(void) { return dirty; }

void ui_draw(void) {
  gfx_render(render_scene, NULL, 0, SCREEN_H);
  dirty = false;
}
