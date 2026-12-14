/* Screens, menus, Market, Missions, How to Play, Pause, and Results for Zombie Tsunami. */
#include <stdio.h>
#include <string.h>
#include "data.h"
#include "draw.h"
#include "game.h"
#include "gfx.h"
#include "plat.h"
#include "ui.h"

UIState ui;

static void start_run(void) {
  game_init(&ui.prof, false, (ui.last_ms ^ (ui.prof.total_runs * 2654435761u)) | 1u);
  ui.screen = SCR_PLAY;
  ui.dirty = true;
}

static void enter_title(void) {
  game_init(&ui.prof, true, 0x7A7B1E01u);
  ui.screen = SCR_TITLE;
  ui.cursor = 0;
  ui.dirty = true;
}

static void open_ticket(int back) {
  ui.tk_back = back;
  lottery_draw(&ui.prof, ui.tk_prize);
  ui.tk_wipe[0] = ui.tk_wipe[1] = 0;
  ui.tk_paid = false;
  ui.tk_ask = false;
  ui.cursor = 0;
  ui.screen = SCR_TICKET;
  ui.dirty = true;
}

static void leave_ticket(void) {
  int back = ui.tk_back;
  if (back == SCR_TITLE) enter_title();
  else { ui.screen = back; ui.cursor = 0; ui.dirty = true; }
}

/* The first scratch settles the card: both prizes are won at once. */
static void pay_ticket(void) {
  if (ui.tk_paid) return;
  ui.tk_paid = true;
  ui.prof.tickets--;
  int won = 0;
  for (int i = 0; i < 2; i++) {
    if (ui.tk_prize[i] == PRIZE_TRY_AGAIN) continue;
    lottery_give(&ui.prof, ui.tk_prize[i]);
    if (ui.tk_prize[i] == PRIZE_NEW_TICKET) mission_add(&ui.prof, EV_TICKET, 1);
    won++;
  }
  if (won) mission_add(&ui.prof, EV_PRIZE, won);
  if (won == 2) mission_add(&ui.prof, EV_TWO_PRIZES, 1);
  save_write(&ui.prof);
}

static int upgrades_owned(void) {
  int n = 0;
  for (int i = 0; i < UPG_COUNT; i++) n += ui.prof.upg[i];
  return n;
}

void ui_init(uint16_t *strip_buf, void *save_scratch_mem) {
  memset(&ui, 0, sizeof ui);
  gfx_buf = strip_buf;
  gfx_y0 = 0;
  gfx_y1 = STRIP_H;
  save_scratch(save_scratch_mem);
  save_load(&ui.prof);
  enter_title();
}

bool ui_frame(uint32_t keys, uint32_t now_ms) {
  uint32_t press = keys & ~ui.last_keys;
  ui.last_keys = keys;

  if (ui.last_ms == 0) ui.last_ms = now_ms;
  uint32_t dt = now_ms - ui.last_ms;
  if (dt > 100) dt = 100;
  ui.last_ms = now_ms;

  /* Home banks any active run's coins/brains/run count from play, pause, or pause subscreens */
  if (press & KB_HOME) {
    if (!g.demo_mode && !g.game_over) {
      game_bank_run();
    }
    save_write(&ui.prof);
    ui.quit = true;
    return false;
  }

  switch (ui.screen) {
    case SCR_TITLE: {
      /* Animate live demo horde behind the logo */
      ui.acc_ms += dt;
      while (ui.acc_ms >= 16) {
        ui.acc_ms -= 16;
        game_step(false, false);
        ui.anim_t++;
        ui.dirty = true;
      }
      if (ui.cursor == 5 && !ui.prof.tickets) ui.cursor = 0;
      if (press & KB_LEFT)  { ui.cursor = ui.cursor == 5 ? 0 : (ui.cursor + 4) % 5; ui.dirty = true; }
      if (press & KB_RIGHT) { ui.cursor = ui.cursor == 5 ? 0 : (ui.cursor + 1) % 5; ui.dirty = true; }
      if ((press & KB_UP) && ui.prof.tickets) { ui.cursor = 5; ui.dirty = true; }
      if ((press & KB_DOWN) && ui.cursor == 5) { ui.cursor = 0; ui.dirty = true; }
      if (press & KB_OK) {
        if (ui.cursor == 5) open_ticket(SCR_TITLE);
        else if (ui.cursor == 0) start_run();
        else if (ui.cursor == 1) { ui.prev_screen = SCR_TITLE; ui.screen = SCR_MARKET; ui.cursor = 0; ui.scroll = 0; ui.dirty = true; }
        else if (ui.cursor == 2) { ui.prev_screen = SCR_TITLE; ui.screen = SCR_MISSIONS; ui.dirty = true; }
        else if (ui.cursor == 3) { ui.prev_screen = SCR_TITLE; ui.screen = SCR_HELP; ui.dirty = true; }
        else { ui.prev_screen = SCR_TITLE; ui.screen = SCR_CREDITS; ui.dirty = true; }
      }
      if (press & KB_BACK) {
        ui.prev_screen = SCR_TITLE;
        ui.screen = SCR_QUIT_ASK;
        ui.cursor = 1;
        ui.dirty = true;
      }
      break;
    }

    case SCR_PLAY: {
      if (press & KB_BACK) {
        ui.screen = SCR_PAUSE;
        ui.cursor = 0;
        ui.dirty = true;
        break;
      }
      bool jdown = (keys & (KB_OK | KB_UP)) != 0;
      bool jpress = (press & (KB_OK | KB_UP)) != 0;
      ui.acc_ms += dt;
      int steps = 0;
      while (ui.acc_ms >= 16 && steps < 4) {
        ui.acc_ms -= 16;
        game_step(jdown, jpress && steps == 0);
        steps++;
        ui.dirty = true;
        if (g.game_over) {
          ui.screen = SCR_RESULTS;
          ui.cursor = 0;
          break;
        }
      }
      if (steps == 0 && jpress) {
        game_step(jdown, true);
        ui.dirty = true;
        if (g.game_over) { ui.screen = SCR_RESULTS; ui.cursor = 0; }
      }
      break;
    }

    case SCR_PAUSE: {
      if (press & KB_UP)   { ui.cursor = (ui.cursor + 3) % 4; ui.dirty = true; }
      if (press & KB_DOWN) { ui.cursor = (ui.cursor + 1) % 4; ui.dirty = true; }
      if (press & KB_BACK) { ui.screen = SCR_PLAY; ui.dirty = true; }
      if (press & KB_OK) {
        if (ui.cursor == 0) { ui.screen = SCR_PLAY; ui.dirty = true; }
        else if (ui.cursor == 1) { ui.prev_screen = SCR_PAUSE; ui.screen = SCR_HELP; ui.dirty = true; }
        else if (ui.cursor == 2) { ui.prev_screen = SCR_PAUSE; ui.screen = SCR_CREDITS; ui.dirty = true; }
        else { ui.prev_screen = SCR_PAUSE; ui.screen = SCR_QUIT_ASK; ui.cursor = 1; ui.dirty = true; }
      }
      break;
    }

    case SCR_QUIT_ASK: {
      if (press & (KB_LEFT | KB_RIGHT | KB_UP | KB_DOWN)) { ui.cursor ^= 1; ui.dirty = true; }
      if (press & KB_BACK) { ui.screen = ui.prev_screen; ui.dirty = true; }
      if (press & KB_OK) {
        if (ui.cursor == 0) {
          if (ui.prev_screen == SCR_PAUSE) game_bank_run();
          save_write(&ui.prof);
          ui.quit = true;
          return false;
        } else {
          ui.screen = ui.prev_screen;
          ui.dirty = true;
        }
      }
      break;
    }

    case SCR_MARKET: {
      if (press & KB_UP) {
        if (ui.cursor > 0) ui.cursor--;
        else ui.cursor = UPG_COUNT - 1;
        ui.dirty = true;
      }
      if (press & KB_DOWN) {
        ui.cursor = (ui.cursor + 1) % UPG_COUNT;
        ui.dirty = true;
      }
      if (ui.cursor < ui.scroll) ui.scroll = ui.cursor;
      if (ui.cursor >= ui.scroll + 5) ui.scroll = ui.cursor - 4;
      if (press & KB_OK) {
        int lvl = ui.prof.upg[ui.cursor];
        int cost = upg_price(ui.cursor, lvl);
        if (lvl < UPG_MAX_LVL && (int)ui.prof.coins >= cost) {
          ui.prof.coins -= (uint32_t)cost;
          ui.prof.upg[ui.cursor] = (uint8_t)(lvl + 1);
          mission_add(&ui.prof, EV_BUY, 1);
          mission_add(&ui.prof, EV_UPGRADES, upgrades_owned());
          save_write(&ui.prof);
          ui.dirty = true;
        }
      }
      if (press & KB_BACK) {
        ui.screen = ui.prev_screen;
        ui.cursor = 0;
        ui.dirty = true;
      }
      break;
    }

    case SCR_MISSIONS:
    case SCR_HELP:
    case SCR_CREDITS: {
      if (press & (KB_BACK | KB_OK)) {
        ui.screen = ui.prev_screen;
        ui.dirty = true;
      }
      break;
    }

    case SCR_RESULTS: {
      /* SCRATCH comes first while a card waits */
      int nb = ui.prof.tickets ? 4 : 3, off = ui.prof.tickets ? 0 : 1;
      if (ui.cursor >= nb) ui.cursor = 0;
      if (press & (KB_LEFT | KB_UP))    { ui.cursor = (ui.cursor + nb - 1) % nb; ui.dirty = true; }
      if (press & (KB_RIGHT | KB_DOWN)) { ui.cursor = (ui.cursor + 1) % nb; ui.dirty = true; }
      if (press & KB_BACK) { enter_title(); }
      if (press & KB_OK) {
        int b = ui.cursor + off;
        if (b == 0) open_ticket(SCR_RESULTS);
        else if (b == 1) start_run();
        else if (b == 2) { ui.prev_screen = SCR_RESULTS; ui.screen = SCR_MARKET; ui.cursor = 0; ui.scroll = 0; ui.dirty = true; }
        else enter_title();
      }
      break;
    }

    case SCR_TICKET: {
      ui.acc_ms += dt;
      while (ui.acc_ms >= 16) {
        ui.acc_ms -= 16;
        for (int i = 0; i < 2; i++)
          if (ui.tk_wipe[i] > 0 && ui.tk_wipe[i] < 16) { ui.tk_wipe[i]++; ui.dirty = true; }
      }
      bool open = ui.tk_wipe[0] >= 16 && ui.tk_wipe[1] >= 16;
      if (ui.tk_ask) {
        if (press & (KB_LEFT | KB_RIGHT | KB_UP | KB_DOWN)) { ui.cursor ^= 1; ui.dirty = true; }
        if (press & KB_BACK) { ui.tk_ask = false; ui.cursor = 0; ui.dirty = true; }
        if (press & KB_OK) {
          if (ui.cursor == 0) {
            ui.prof.tickets--;
            ui.prof.coins += TICKET_SELL;
            mission_add(&ui.prof, EV_SELL, 1);
            save_write(&ui.prof);
            leave_ticket();
          } else {
            ui.tk_ask = false;
            ui.cursor = 0;
            ui.dirty = true;
          }
        }
        break;
      }
      if (press & (KB_LEFT | KB_RIGHT)) { ui.cursor ^= 1; ui.dirty = true; }
      if (press & KB_BACK) {
        if (!ui.tk_paid) { ui.tk_ask = true; ui.cursor = 1; ui.dirty = true; }
        else leave_ticket();
        break;
      }
      if (press & KB_OK) {
        if (open) {
          if (ui.prof.tickets) open_ticket(ui.tk_back);
          else leave_ticket();
        } else {
          int z = ui.tk_wipe[ui.cursor] ? ui.cursor ^ 1 : ui.cursor;
          if (!ui.tk_wipe[z]) {
            pay_ticket();
            ui.tk_wipe[z] = 1;
            ui.cursor = z ^ 1;
            ui.dirty = true;
          }
        }
      }
      break;
    }
  }
  return !ui.quit;
}

bool ui_dirty(void) { return ui.dirty; }

/* ------------------------------------------------------------------ Screen Drawing */
static void draw_title(void) {
  draw_world(false);
  draw_spr(SPR_LOGO, 160, 62, false);

  /* Stats ribbon, or the waiting scratch card */
  char st[48];
  if (ui.prof.tickets) {
    bool sel = ui.cursor == 5;
    snprintf(st, sizeof st, ui.prof.tickets > 1 ? "TICKET WON! x%d" : "TICKET WON!", ui.prof.tickets);
    draw_box(54, 120, 212, 18, sel ? 0x2DC4 : 0x1083, sel ? 0xFFE0 : 0x87E0);
    draw_font_center_shadow(0, 160, 123, st, 0xFFE0);
  } else {
    snprintf(st, sizeof st, "BEST %lum   COINS %lu", (unsigned long)ui.prof.best_dist, (unsigned long)ui.prof.coins);
    draw_box(54, 120, 212, 18, 0x1083, 0x87E0);
    draw_font_center_shadow(0, 160, 123, st, 0xFFE0);
  }

  /* 5 Crisp Menu Pills */
  static const char *const BTN[5] = { "PLAY", "MARKET", "MISSIONS", "HELP", "CREDITS" };
  for (int i = 0; i < 5; i++) {
    int bx = 5 + i * 63;
    int by = 148;
    bool sel = (ui.cursor == i);
    color_t bg = sel ? 0x2DC4 : 0x18C4;
    color_t bd = sel ? 0xFFE0 : 0x5AEB;
    draw_box(bx, by, 58, 25, bg, bd);
    draw_font_center_shadow(0, bx + 29, by + 7, BTN[i], sel ? 0xFFFF : 0xCE79);
  }

  /* Always-visible key line */
  gfx_fill(0, 222, SCREEN_W, 18, 0x1083);
  draw_font_center(0, 160, 225, ui.prof.tickets ? "OK select  |  Up ticket  |  Home quit" : "OK select  |  Arrows move  |  Home quit", 0xDEFB);
}

static void draw_market(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, 0x18C5);
  /* Header */
  gfx_fill(0, 0, SCREEN_W, 28, 0x2907);
  gfx_fill(0, 28, SCREEN_W, 2, 0x87E0);
  draw_font_shadow(2, 10, 4, "MARKET", 0x87E0);
  draw_spr(SPR_COIN_0, 232, 14, false);
  char cb[24];
  snprintf(cb, sizeof cb, "%lu", (unsigned long)ui.prof.coins);
  draw_font_shadow(1, 244, 7, cb, 0xFFE0);

  /* 5 Visible Upgrade Rows */
  for (int r = 0; r < 5; r++) {
    int idx = ui.scroll + r;
    if (idx >= UPG_COUNT) break;
    int y = 34 + r * 36;
    bool sel = (idx == ui.cursor);
    int lvl = ui.prof.upg[idx];
    int cost = upg_price(idx, lvl);
    bool can_buy = (lvl < UPG_MAX_LVL && (int)ui.prof.coins >= cost);

    draw_box(8, y, 304, 33, sel ? 0x2989 : 0x2126, sel ? 0xFFE0 : 0x4A69);
    draw_spr(upg_icon_spr(idx), 26, y + 16, false);
    draw_font_shadow(1, 44, y + 3, upg_name(idx), sel ? 0xFFFF : 0xDEFB);
    draw_font(0, 44, y + 18, upg_desc(idx), 0xAD55);

    /* Level pips (4 slots) */
    for (int p = 0; p < UPG_MAX_LVL; p++) {
      gfx_fill(198 + p * 11, y + 12, 8, 9, p < lvl ? 0x87E0 : 0x39E7);
    }

    /* Price / MAX pill */
    if (lvl >= UPG_MAX_LVL) {
      draw_box(248, y + 6, 56, 20, 0x1D84, 0x87E0);
      draw_font_center(0, 276, y + 10, "MAX", 0xFFFF);
    } else {
      char pb[16];
      snprintf(pb, sizeof pb, "%d", cost);
      draw_box(248, y + 6, 56, 20, can_buy ? 0x2DC4 : 0x4186, can_buy ? 0xFFE0 : 0x7BEF);
      draw_font_center(1, 276, y + 8, pb, can_buy ? 0xFFE0 : 0xAD55);
    }
  }

  gfx_fill(0, 220, SCREEN_W, 20, 0x1083);
  draw_font_center(0, 160, 224, "OK buy upgrade  |  Up/Down scroll  |  Back return", 0xDEFB);
}

/* Words on up to three lines within w pixels */
static void draw_wrap(int fidx, int x, int y, int w, int lh, const char *t, color_t col) {
  char line[96];
  for (int ln = 0; ln < 3 && *t; ln++) {
    int fit = 0;
    for (const char *e = t;;) {
      while (*e && *e != ' ') e++;
      int len = (int)(e - t);
      if (len >= (int)sizeof line) break;
      memcpy(line, t, (size_t)len);
      line[len] = 0;
      if (fit && draw_font_width(fidx, line) > w) break;
      fit = len;
      if (!*e) break;
      e++;
    }
    if (!fit) break;
    memcpy(line, t, (size_t)fit);
    line[fit] = 0;
    draw_font_shadow(fidx, x, y + ln * lh, line, col);
    t += fit;
    while (*t == ' ') t++;
  }
}

static void draw_missions(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, 0x18C5);
  gfx_fill(0, 0, SCREEN_W, 28, 0x2907);
  gfx_fill(0, 28, SCREEN_W, 2, 0xFFE0);
  draw_font_shadow(2, 10, 4, "MISSIONS", 0xFFE0);
  char hb[24];
  snprintf(hb, sizeof hb, "POTION %d", ui.prof.level);
  draw_font_shadow(1, 310 - draw_font_width(1, hb), 7, hb, 0x87E0);

  for (int i = 0; i < MISSION_SLOTS; i++) {
    int y = 36 + i * 46;
    MissionSlot *ms = &ui.prof.missions[i];
    draw_box(12, y, 296, 42, ms->done ? 0x1A44 : 0x2126, ms->done ? 0x87E0 : 0x5AEB);
    char desc[96], prog[32];
    mission_format(ms, desc, sizeof desc);
    draw_wrap(0, 20, y + 3, 196, 12, desc, 0xFFFF);
    if (ms->done) {
      draw_font_center_shadow(1, 262, y + 13, "DONE!", 0x87E0);
    } else {
      snprintf(prog, sizeof prog, "%d / %d", ms->prog, ms->target);
      draw_font_center(0, 262, y + 6, prog, 0x87E0);
      int bw = 80;
      gfx_fill(222, y + 23, bw, 8, 0x1083);
      int fill = ms->target ? (bw * ms->prog / ms->target) : 0;
      if (fill > bw) fill = bw;
      if (fill > 0) gfx_fill(222, y + 23, fill, 8, 0x87E0);
    }
  }

  /* Reward, brain tank and tickets */
  draw_box(12, 176, 296, 38, 0x2126, 0x87E0);
  draw_spr(SPR_BRAIN, 30, 195, false);
  char sb[64];
  snprintf(sb, sizeof sb, "NEXT MISSION: +%d COINS", mission_reward(&ui.prof));
  draw_font_shadow(0, 46, 182, sb, 0xFFE0);
  snprintf(sb, sizeof sb, "BRAIN TANK: %d/100   TICKETS: %d", ui.prof.brains_tank, ui.prof.tickets);
  draw_font(0, 46, 197, sb, 0xC7E8);

  gfx_fill(0, 220, SCREEN_W, 20, 0x1083);
  draw_font_center(0, 160, 224, "OK or Back to return", 0xDEFB);
}

static void draw_help(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, 0x18C5);
  gfx_fill(0, 0, SCREEN_W, 28, 0x2907);
  gfx_fill(0, 28, SCREEN_W, 2, 0x07FF);
  draw_font_shadow(2, 10, 4, "HOW TO PLAY", 0x07FF);

  draw_box(12, 36, 296, 176, 0x2126, 0x5AEB);
  draw_font_shadow(1, 22, 44, "CONTROLS", 0xFFE0);
  draw_font(0, 22, 61, "OK / Up / 8: Tap for hop, hold for high jump", 0xFFFF);
  draw_font(0, 22, 74, "Ninja: Press jump again mid-air to double jump", 0xFFFF);
  draw_font(0, 22, 87, "Dragon / Balloon / Tsunami: Hold jump to rise", 0xFFFF);

  draw_font_shadow(1, 22, 105, "VEHICLES, LIGHTS & TUNNELS", 0x87E0);
  draw_font(0, 22, 122, "Flip Car: 4  Bus: 8  Tank: 12  Plane: 16", 0xFFFF);
  draw_font(0, 22, 135, "Touch red traffic lights to turn them green (+5)", 0xDEFB);
  draw_font(0, 22, 148, "Duck under flying helicopters; cross tunnels!", 0xDEFB);

  draw_font_shadow(1, 22, 166, "Z-BOXES & LOTTERY TICKETS", 0x07FF);
  draw_font(0, 22, 183, "Grab '?' Z-Boxes for 8 transformations.", 0xFFFF);
  draw_font(0, 22, 196, "Every 100 brains win a scratch card.", 0xDEFB);

  gfx_fill(0, 220, SCREEN_W, 20, 0x1083);
  draw_font_center(0, 160, 224, "OK or Back to return", 0xDEFB);
}

static void draw_credits(void) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, 0x18C5);
  gfx_fill(0, 0, SCREEN_W, 28, 0x2907);
  gfx_fill(0, 28, SCREEN_W, 2, 0x87E0);
  draw_font_shadow(2, 10, 4, "CREDITS", 0x87E0);

  draw_box(16, 42, 288, 162, 0x2126, 0x5AEB);
  draw_font_center_shadow(1, 160, 56, "ZOMBIE TSUNAMI", 0x87E0);
  draw_font_center(0, 160, 82, "Inspired by Zombie Tsunami by Mobigame.", 0xFFFF);
  draw_font_center(0, 160, 98, "Not affiliated with Mobigame.", 0xDEFB);
  draw_font_center(0, 160, 122, "Font: Berlin Sans FB Demi (Font Bureau).", 0xAD55);
  draw_font_center_shadow(1, 160, 152, "Made as part of NumPlay.", 0xFFE0);
  draw_font_center(0, 160, 178, "Built for NumWorks calculators.", 0xDEFB);

  gfx_fill(0, 220, SCREEN_W, 20, 0x1083);
  draw_font_center(0, 160, 224, "OK or Back to return", 0xDEFB);
}

static void draw_pause(void) {
  draw_world(true);
  draw_box(84, 46, 152, 144, 0x18C5, 0x87E0);
  draw_font_center_shadow(2, 160, 54, "PAUSED", 0x87E0);
  static const char *const ITEMS[4] = { "Resume", "How to play", "Credits", "Quit game" };
  for (int i = 0; i < 4; i++) {
    int y = 84 + i * 24;
    bool sel = (ui.cursor == i);
    draw_box(100, y, 120, 21, sel ? 0x2DC4 : 0x2126, sel ? 0xFFE0 : 0x4A69);
    draw_font_center_shadow(1, 160, y + 3, ITEMS[i], sel ? 0xFFFF : 0xCE79);
  }
  gfx_fill(0, 222, SCREEN_W, 18, 0x1083);
  draw_font_center(0, 160, 225, "Up/Down Pick   OK Select   Back Resume", 0xDEFB);
}

static void draw_quit_ask(void) {
  if (ui.prev_screen == SCR_PAUSE) draw_world(false);
  else draw_title();
  draw_box(66, 78, 188, 84, 0x18C5, 0xFFE0);
  draw_font_center_shadow(1, 160, 92, "Quit Zombie Tsunami?", 0xFFFF);
  for (int i = 0; i < 2; i++) {
    int bx = 86 + i * 82;
    bool sel = (ui.cursor == i);
    draw_box(bx, 122, 66, 24, sel ? (i == 0 ? 0xB800 : 0x2DC4) : 0x2126, sel ? 0xFFE0 : 0x5AEB);
    draw_font_center_shadow(1, bx + 33, 126, i == 0 ? "Quit" : "Stay", 0xFFFF);
  }
  gfx_fill(0, 222, SCREEN_W, 18, 0x1083);
  draw_font_center(0, 160, 225, "Left/Right Pick   OK Select   Back Cancel", 0xDEFB);
}

static void draw_results(void) {
  draw_world(false);
  draw_box(26, 22, 268, 192, 0x18C5, 0x87E0);
  draw_font_center_shadow(2, 160, 28, g.new_record ? "NEW RECORD!" : "GAME OVER", g.new_record ? 0xFFE0 : 0xF8A0);

  char line[48];
  snprintf(line, sizeof line, "Distance: %dm   (Best: %lum)", FX2I(g.dist_m), (unsigned long)ui.prof.best_dist);
  draw_font_center_shadow(1, 160, 56, line, 0xFFFF);

  if (g.missions_done) snprintf(line, sizeof line, "Missions: %d   +%d coins", g.missions_done, g.missions_paid);
  else snprintf(line, sizeof line, "Peak Horde: %d   Flips: %d", g.peak_horde, g.run_flips);
  draw_font_center(0, 160, 76, line, g.missions_done ? 0x87E0 : 0xDEFB);

  draw_spr(SPR_COIN_0, 72, 100, false);
  snprintf(line, sizeof line, "+%d Coins  (Total: %lu)", g.run_coins, (unsigned long)ui.prof.coins);
  draw_font_shadow(1, 84, 93, line, 0xFFE0);

  draw_spr(SPR_BRAIN, 72, 122, false);
  snprintf(line, sizeof line, "+%d Brains  (Tank: %d/100)", g.run_brains, ui.prof.brains_tank);
  draw_font_shadow(0, 86, 116, line, 0x87E0);

  if (g.tickets_won) {
    draw_box(38, 134, 244, 24, 0x2945, 0xFFE0);
    draw_spr(SPR_CHEST, 54, 146, false);
    draw_font_center_shadow(1, 166, 138, "Ticket won!", 0xFFE0);
  } else {
    draw_font_center(0, 160, 131, "100 BRAINS = SCRATCH CARD", 0xDEFB);
    gfx_fill(48, 146, 224, 10, 0x1083);
    int fill = (224 * ui.prof.brains_tank) / 100;
    if (fill > 0) gfx_fill(48, 146, fill, 10, 0x87E0);
  }

  static const char *const RBTN[4] = { "SCRATCH", "RETRY", "MARKET", "TITLE" };
  int nb = ui.prof.tickets ? 4 : 3, off = ui.prof.tickets ? 0 : 1;
  int bw = nb == 4 ? 60 : 72, step = nb == 4 ? 64 : 82, x0 = 160 - (step * (nb - 1) + bw) / 2;
  for (int i = 0; i < nb; i++) {
    int bx = x0 + i * step;
    bool sel = (ui.cursor == i);
    draw_box(bx, 168, bw, 26, sel ? 0x2DC4 : 0x2126, sel ? 0xFFE0 : 0x5AEB);
    draw_font_center_shadow(nb == 4 ? 0 : 1, bx + bw / 2, nb == 4 ? 175 : 173, RBTN[i + off], 0xFFFF);
  }
  gfx_fill(0, 222, SCREEN_W, 18, 0x1083);
  draw_font_center(0, 160, 225, "Left/Right Pick   OK Select   Home Quit", 0xDEFB);
}

static void draw_ticket(void) {
  draw_spr(SPR_TICKET, 0, 0, false);
  gfx_fill(0, 213, SCREEN_W, SCREEN_H - 213, 0x1083);
  int shift = TICKET_ZONE[1][0] - TICKET_ZONE[0][0];
  bool open = ui.tk_wipe[0] >= 16 && ui.tk_wipe[1] >= 16;
  for (int i = 0; i < 2; i++) {
    const int16_t *zr = TICKET_ZONE[i];
    int k = ui.tk_prize[i];
    int spr = SPR_PRIZE_0 + (k >= PRIZE_NEW_BG ? 11 : k);
    if (ui.tk_wipe[i]) draw_spr(spr, i ? shift : 0, 0, false);
    if (ui.tk_wipe[i] < 16) {
      /* The cover scratched away left to right */
      draw_clip_x0 = zr[0] + zr[2] * ui.tk_wipe[i] / 16;
      draw_spr(i ? SPR_TICKET_COVER_R : SPR_TICKET_COVER_L, 0, 0, false);
      draw_clip_x0 = 0;
    }
    if (ui.tk_wipe[i] >= 16) {
      const char *t = prize_text(k >= PRIZE_NEW_BG ? PRIZE_TRY_AGAIN : k);
      int cx = zr[0] + zr[2] / 2, w = draw_font_width(1, t) + 10;
      draw_box(cx - w / 2, zr[1] + zr[3] - 6, w, 19, 0x18C5, k >= PRIZE_NEW_BG ? 0x7BEF : 0xFFE0);
      draw_font_center_shadow(1, cx, zr[1] + zr[3] - 4, t, k >= PRIZE_NEW_BG ? 0xDEFB : 0xFFE0);
    }
    if (!open && !ui.tk_ask && ui.cursor == i && ui.tk_wipe[i] == 0) {
      int x = zr[0] - 3, y = zr[1] - 3, w = zr[2] + 6, h = zr[3] + 6;
      gfx_fill(x, y, w, 3, 0xFFE0);
      gfx_fill(x, y + h - 3, w, 3, 0xFFE0);
      gfx_fill(x, y, 3, h, 0xFFE0);
      gfx_fill(x + w - 3, y, 3, h, 0xFFE0);
    }
  }
  if (ui.tk_ask) {
    draw_box(40, 70, 240, 92, 0x18C5, 0xFFE0);
    draw_font_center_shadow(1, 160, 78, "Sell this ticket?", 0xFFFF);
    char q[40];
    snprintf(q, sizeof q, "For %d coins", TICKET_SELL);
    draw_font_center(0, 160, 100, q, 0xFFE0);
    for (int i = 0; i < 2; i++) {
      int bx = 86 + i * 82;
      bool sel = (ui.cursor == i);
      draw_box(bx, 124, 66, 24, sel ? 0x2DC4 : 0x2126, sel ? 0xFFE0 : 0x5AEB);
      draw_font_center_shadow(1, bx + 33, 128, i == 0 ? "Sell" : "Keep", 0xFFFF);
    }
  }
  const char *keys = ui.tk_ask ? "Left/Right Pick   OK Select   Back Keep"
                   : open ? (ui.prof.tickets ? "OK next ticket" : "OK collect")
                   : ui.tk_paid ? "OK scratch   Left/Right pick"
                   : "OK scratch   Left/Right pick   Back sell";
  draw_font_center(0, 160, 225, keys, 0xDEFB);
}

void ui_draw(void) {
  for (int y0 = 0; y0 < SCREEN_H; y0 += STRIP_H) {
    gfx_y0 = y0;
    gfx_y1 = (y0 + STRIP_H <= SCREEN_H) ? (y0 + STRIP_H) : SCREEN_H;
    switch (ui.screen) {
      case SCR_TITLE:    draw_title(); break;
      case SCR_PLAY:     draw_world(true); break;
      case SCR_PAUSE:    draw_pause(); break;
      case SCR_QUIT_ASK: draw_quit_ask(); break;
      case SCR_MARKET:   draw_market(); break;
      case SCR_MISSIONS: draw_missions(); break;
      case SCR_HELP:     draw_help(); break;
      case SCR_CREDITS:  draw_credits(); break;
      case SCR_RESULTS:  draw_results(); break;
      case SCR_TICKET:   draw_ticket(); break;
    }
    np_push(0, y0, SCREEN_W, gfx_y1 - y0, gfx_buf);
  }
  ui.dirty = false;
}
