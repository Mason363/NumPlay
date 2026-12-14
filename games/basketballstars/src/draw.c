/* Drawing: the court at 0.4 of the original's 800 x 480, its HUD and messages, and the menus. */
#include "draw.h"
#include "plat.h"
#include "res.h"
#include "ui.h"
#include <math.h>
#include <stdio.h>

#define BAND_H 24
#define FLOOR_SY 168
#define COURT_H 192
static uint16_t s_band[SCR_W * BAND_H];

#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define WHITE 0xFFFF
#define BLACK 0x0000
#define ORANGE RGB(255, 153, 0)
#define CYAN RGB(0, 204, 255)
#define PURPLE RGB(51, 0, 153)
#define LIME RGB(205, 240, 15)
#define GREEN RGB(177, 254, 0)
#define KEYBG RGB(16, 14, 40)
#define KEYFG RGB(225, 225, 245)

static int sxf(float x) { return (int)floorf(x * 0.4f + 0.5f); }

/* ---- shared pieces ---- */

static void key_line(int by, int bh, int y, const char *a, const char *b) {
  ui_fill_band(s_band, by, bh, 0, y, SCR_W, SCR_H - y, KEYBG);
  if (b) {
    ui_text(s_band, by, bh, FONT_SMALL, 160, y + 4, a, KEYFG, 0);
    ui_text(s_band, by, bh, FONT_SMALL, 160, y + 20, b, KEYFG, 0);
  } else {
    ui_text(s_band, by, bh, FONT_SMALL, 160, y + (SCR_H - y - 14) / 2, a, KEYFG, 0);
  }
}

static void title_text(int by, int bh, int y, const char *s) {
  ui_text_stroke(s_band, by, bh, FONT_MID, 160, y, s, CYAN, PURPLE, 2, 0);
}

static void button(int by, int bh, int cx, int cy, const char *s, bool sel) {
  res_blit_band(s_band, by, bh, sel ? SPR_BTN_ON : SPR_BTN_OFF, cx, cy, false);
  ui_text_stroke(s_band, by, bh, FONT_MID, cx, cy - 10, s, sel ? WHITE : RGB(200, 200, 230), PURPLE, 1, 0);
}

static void shadow(int by, int bh, int cx, int cy, int rx, int ry, int keep) {
  if (rx < 1 || ry < 1) return;
  for (int y = cy - ry; y <= cy + ry; y++) {
    if (y < by || y >= by + bh) continue;
    float t = (float)(y - cy) / ry;
    int w = (int)(rx * sqrtf(1 - t * t));
    ui_dim_band(s_band, by, bh, cx - w, y, 2 * w + 1, 1, keep);
  }
}

/* ---- players: the original's head, jersey, hands and shoes, posed per animation ---- */

typedef struct { int hx, hy, bx, by, fx, fy, kx, ky, f1x, f1y, f2x, f2y, ballx, bally; bool ball; } Pose;

static float a_len(const Player *p) {
  static const float D[A_COUNT] = {22, 19, 8, 0, 9.1f, 24, 15, 24, 13, 4, 4, 10.45f, 29.7f, 15, 19, 6, 6, 5, 10, 5, 0, 5};
  float d = D[p->anim] / 30.f;
  if (p->wb && (p->anim == A_IDLE || p->anim == A_RUN)) d = 13 / 30.f;
  return d > 0 ? d : 1;
}

static void pose_of(const Game *g, const Player *p, Pose *o) {
  float t = p->anim_t / a_len(p);
  if (t > 1) t = 1;
  float s2 = sinf(6.2831853f * t);
  int bob = 0;
  /* the original's bind pose at 0.29 scale: head, body, front and back hand, front and back shoe */
  o->hx = -4; o->hy = -41; o->bx = -3; o->by = -17;
  o->fx = 9; o->fy = -16; o->kx = -14; o->ky = -15;
  o->f1x = 3; o->f1y = -3; o->f2x = -4; o->f2y = -2;
  bool holding = p->with_ball && !g->ball.visible;
  switch (p->anim) {
    case A_IDLE: bob = s2 > 0 ? 1 : 0; break;
    case A_RUN:
      o->f1x += (int)(4 * s2); o->f2x -= (int)(4 * s2);
      o->f1y -= s2 > 0 ? (int)(2 * s2) : 0; o->f2y -= s2 < 0 ? (int)(-2 * s2) : 0;
      bob = (int)(fabsf(s2) + .5f);
      o->fx += (int)(-3 * s2); o->kx += (int)(3 * s2);
      break;
    case A_FLY:
      o->f1y -= 4; o->f2y -= 2; o->f1x += 2; o->f2x -= 1;
      if (holding) { o->fx = 6; o->fy = -36; o->kx = -4; o->ky = -34; }
      else { o->fx = 7; o->fy = -40; o->kx = -7; o->ky = -38; }
      break;
    case A_LANDING: bob = 2; o->f1x += 1; o->f2x -= 1; break;
    case A_THROW_LAND: {
      float k = t < .5f ? t * 2 : 1;
      o->fy = -16 - (int)(22 * k); o->fx = 9 - (int)(3 * k); o->ky = -15 - (int)(18 * k);
      break;
    }
    case A_DUNK1: case A_DUNK2: case A_DUNK3: case A_MEGA: case A_MEGA_END:
      o->fx = 12; o->fy = -44; o->kx = -8; o->ky = -30; o->f1y -= 4; o->f2y -= 2; o->f2x -= 3;
      break;
    case A_STEAL: {
      float k = t < .6f ? t / .6f : 1 - (t - .6f) / .4f;
      o->fx = 9 + (int)(10 * k); o->fy = -16 + (int)(6 * k); o->bx += (int)(2 * k); o->hx += (int)(3 * k); bob = (int)(2 * k);
      break;
    }
    case A_STUN: o->hx += (int)(2 * sinf(25 * p->anim_t)); o->fy = -10; o->ky = -10; break;
    case A_SAD: bob = 2; o->hy += 2; o->fy = -10; o->ky = -10; break;
    case A_HAPPY: bob = -(int)(5 * fabsf(s2)); o->fx = 8; o->fy = -42; o->kx = -12; o->ky = -42; break;
    case A_BLOCK_START: case A_BLOCK_END: o->fx = 6; o->fy = -42; o->kx = -7; o->ky = -42; break;
    case A_PUMP_START: case A_PUMP_END: o->fx = 6; o->fy = -34; o->kx = -4; o->ky = -32; break;
    case A_DASH: case A_MD_START: case A_MD_MID: case A_MD_END:
      o->hx += 4; o->bx += 2; o->fx += 2; o->kx -= 2; o->f1x += 3; o->f2x -= 3; bob = 1;
      break;
    default: break;
  }
  if (p->blocked_pump) {
    if (p->with_ball) { o->fx = 6; o->fy = -34; o->kx = -4; o->ky = -32; }
    else { o->fx = 6; o->fy = -42; o->kx = -7; o->ky = -42; }
  }
  o->hy += bob; o->by += bob; o->fy += bob; o->ky += bob;
  bool dunking = p->anim >= A_DUNK1 && p->anim <= A_DUNK3;
  o->ball = (holding || (dunking && !g->ball.visible && p->tween)) && g->ball.owner != -2;
  o->ballx = o->fx + 3;
  o->bally = o->fy - 6;
  if (o->ball && (p->anim == A_IDLE || p->anim == A_RUN) && !p->blocked_pump) {
    /* dribbling: the ball goes down to the floor and back in one loop of the animation */
    float d = fabsf(sinf(3.1415927f * t * (p->anim == A_RUN ? 2 : 1)));
    o->ballx = o->fx + 2;
    o->bally = o->fy + 4 + (int)((-7 - (o->fy + 4)) * d);
  }
}

static void draw_player(int by, int bh, const Game *g, const Player *p, int shake) {
  if (p->scale < .5f) return;
  int x = sxf(p->x) + shake, y = sxf(p->y + 35);
  if (y - 60 >= by + bh || y + 8 <= by) return;
  Pose o;
  pose_of(g, p, &o);
  int f = p->face_right ? 1 : -1;
  bool fl = !p->face_right;
  int hand = SPR_HAND_0 + (p->hand % 3), shoe = SPR_SHOE_0 + (p->leg % 6);
  res_blit_band(s_band, by, bh, hand, x + f * o.kx, y + o.ky, fl);
  res_blit_band(s_band, by, bh, shoe, x + f * o.f2x, y + o.f2y, fl);
  res_blit_band(s_band, by, bh, shoe, x + f * o.f1x, y + o.f1y, fl);
  res_blit_band(s_band, by, bh, SPR_BODY_0 + p->body, x + f * o.bx, y + o.by, fl);
  res_blit_band(s_band, by, bh, SPR_HEAD_0 + p->head, x + f * o.hx, y + o.hy, fl);
  if (o.ball) res_blit_band(s_band, by, bh, SPR_BALL_0 + ((g->tick >> 2) & 7), x + f * o.ballx, y + o.bally, false);
  res_blit_band(s_band, by, bh, hand, x + f * o.fx, y + o.fy, fl);
  if (p->anim == A_STUN) {
    uint16_t c = RGB(255, 235, 60);
    int k = (int)(p->anim_t * 12) & 3;
    ui_fill_band(s_band, by, bh, x - 8 + 2 * k, y - 60, 3, 3, c);
    ui_fill_band(s_band, by, bh, x + 6 - 2 * k, y - 62, 3, 3, c);
  }
}

static void draw_floor_marks(int by, int bh, const Game *g, int shake) {
  if (by + bh <= FLOOR_SY - 8 || by > FLOOR_SY + 8) return;
  for (int i = 0; i < g->np; i++) {
    const Player *p = &g->pl[i];
    if (p->scale < .5f) continue;
    int x = sxf(p->x) + shake;
    float h = 385 - p->y;
    if (h < 0) h = 0;
    if (p->ctrl == CTRL_P1) res_blit_band(s_band, by, bh, SPR_RING_0, x, FLOOR_SY, false);
    else if (p->ctrl == CTRL_P2) res_blit_band(s_band, by, bh, SPR_RING_1, x, FLOOR_SY, false);
    else shadow(by, bh, x, FLOOR_SY, 11 - (int)(h / 60), 3, 120 + (int)(h / 2));
  }
  const Ball *b = &g->ball;
  if (b->visible && b->y < 420) {
    float h = 402 - b->y;
    if (h < 0) h = 0;
    if (h < 400) shadow(by, bh, sxf(b->x) + shake, FLOOR_SY, 5, 2, 110 + (int)(h * 146 / 400));
  }
}

/* ---- HUD: InfoPanelGUI, TimerObject, EnergyBar ---- */

static void energy_icon(int by, int bh, int cx, int cy, const Player *p) {
  int id = p->super_id & 3;
  res_blit_band(s_band, by, bh, SPR_SUPER_BG, cx, cy, false);
  res_blit_band(s_band, by, bh, SPR_SUPER_0 + id, cx, cy, false);
  if (p->ready_super) return;
  /* the empty icon covers all but an arc that grows anticlockwise from the top, in steps of 10 degrees */
  int frame = p->cooldown > 0 ? (int)(36 * p->energy / p->cooldown) : 36;
  float th = 10.0f * frame;
  Sprite s;
  if (!res_sprite(SPR_SUPER_EMPTY_0 + id, &s)) return;
  int x0 = cx + s.ox, y0 = cy + s.oy;
  for (int ry = 0; ry < s.h; ry++) {
    int sy = y0 + ry;
    if (sy < by || sy >= by + bh) continue;
    uint16_t *dst = s_band + (sy - by) * SCR_W;
    for (int rx = 0; rx < s.w; rx++) {
      int sx = x0 + rx;
      if (sx < 0 || sx >= SCR_W) continue;
      int pi = ry * s.w + rx;
      uint8_t idx = (pi & 1) ? (s.px[pi >> 1] >> 4) : (s.px[pi >> 1] & 15);
      if (!idx) continue;
      float a = atan2f((float)(sy - cy), (float)(sx - cx)) * 57.29578f;
      float d = fmodf(-90 - a + 720, 360);
      if (d < th) continue;
      dst[sx] = (uint16_t)(s.pal[idx * 2] | (s.pal[idx * 2 + 1] << 8));
    }
  }
}

static void timer_text(const Game *g, char *out) {
  float e = g->end_t - g->match_t;
  if (e <= 0) {
    snprintf(out, 8, "00.0");
  } else if (e >= 60) {
    int i = (int)(e - 60);
    snprintf(out, 8, "1:%02d", i);
  } else {
    int s = (int)e, a = (int)(10 * (e - s));
    snprintf(out, 8, e >= 10 ? "%d.%d" : "0%d.%d", s, a);
  }
}

static void draw_hud(int by, int bh, const Game *g) {
  if (by >= 48) return;
  res_blit_band(s_band, by, bh, SPR_PANEL, 160, 22, false);
  res_blit_band(s_band, by, bh, SPR_EMB_S_0 + g->team[0], 120, 17, false);
  res_blit_band(s_band, by, bh, SPR_EMB_S_0 + (g->training ? g->team[0] : g->team[1]), 201, 17, false);
  char s0[6], s1[6], tm[8];
  snprintf(s0, sizeof(s0), "%u", g->score[0]);
  snprintf(s1, sizeof(s1), "%u", g->score[1]);
  int top = 26 - res_font_ascent(FONT_SCORE);
  ui_text_stroke(s_band, by, bh, FONT_SCORE, 156, top, s0, ORANGE, BLACK, 1, 1);
  ui_text_stroke(s_band, by, bh, FONT_SCORE, 166, top, s1, ORANGE, BLACK, 1, -1);
  if (!g->training) {
    timer_text(g, tm);
    int ty = 31 - res_font_ascent(FONT_CLOCK) / 2 - 2;
    ui_text(s_band, by, bh, FONT_CLOCK, 161, ty + 1, tm, RGB(40, 40, 20), 0);
    ui_text(s_band, by, bh, FONT_CLOCK, 160, ty, tm, LIME, 0);
  }
  for (int i = 0; i < g->np; i++) {
    const Player *p = &g->pl[i];
    if (p->ctrl == CTRL_AI) continue;
    int x = g->mode != MODE_2P ? 18 : (p->ctrl == CTRL_P1 ? 74 : 246);
    energy_icon(by, bh, x, 18, p);
  }
}

/* ---- messages: MessageInfo and CountDownObject ---- */

static float back_out(float k) {
  const float s = 1.70158f;
  k -= 1;
  return k * k * ((s + 1) * k + s) + 1;
}

static void msg_line(int by, int bh, float scale, int cy, const char *s) {
  if (!*s) return;
  int font = scale < .45f ? FONT_SMALL : scale < .8f ? FONT_MID : FONT_BIG;
  int th = font == FONT_BIG ? 2 : 1;
  int y = cy - res_font_ascent(font) / 2 - (font == FONT_BIG ? 3 : 1);
  ui_text_stroke(s_band, by, bh, font, 160, y, s, ORANGE, BLACK, th, 0);
}

static void draw_messages(int by, int bh, const Game *g) {
  if (by >= COURT_H) return;
  if (g->msg_t > 0 && g->msg1) {
    float e = .72f - g->msg_t, sc;
    if (e < .27f) sc = .2f + .8f * back_out(e / .27f);
    else sc = 1 - .1f * back_out((e - .27f) / .45f);
    if (*g->msg2) {
      msg_line(by, bh, sc, 96 - (int)(16 * sc), g->msg1);
      msg_line(by, bh, sc, 96 + (int)(16 * sc), g->msg2);
    } else {
      msg_line(by, bh, sc, 96, g->msg1);
    }
  }
  if (!g->playing && g->count_t > 0 && !g->finished) {
    int k = (int)(3 * g->count_t);
    if (k < 4) {
      static const char *C[4] = {"3", "2", "1", "GO!!!"};
      float e = g->count_t - k / 3.0f;
      float sc = e < .1f ? .2f + .8f * back_out(e / .1f) : 1;
      msg_line(by, bh, sc, 68, C[k]);
    }
  }
}

/* ---- the match ---- */

static void draw_court(int by, int bh, const Game *g) {
  int shake = g->shake ? ((g->shake & 1) ? 2 : -2) : 0;
  if (by < COURT_H) {
    res_blit_band(s_band, by, bh, SPR_COURT_BG, shake, 0, false);
    if (shake > 0) ui_fill_band(s_band, by, bh, 0, 0, shake, COURT_H, BLACK);
    if (shake < 0) ui_fill_band(s_band, by, bh, SCR_W + shake, 0, -shake, COURT_H, BLACK);
    res_blit_band(s_band, by, bh, SPR_BASKET, 22 + shake, 80, false);
    res_blit_band(s_band, by, bh, SPR_BASKET, 298 + shake, 80, true);
    draw_floor_marks(by, bh, g, shake);
    for (int i = 0; i < g->np; i++) draw_player(by, bh, g, &g->pl[i], shake);
    const Ball *b = &g->ball;
    if (b->visible) {
      int k = (int)(b->rot * (8 / 6.2831853f) + .5f) & 7;
      res_blit_band(s_band, by, bh, SPR_BALL_0 + k, sxf(b->x) + shake, sxf(b->y), false);
    }
    for (int k = 0; k < 2; k++) {
      int cx = (k == 0 ? 22 : 298) + shake;
      float t = g->shield_t[k];
      if (!g->shield_on[k]) {
        res_blit_band(s_band, by, bh, SPR_RIM_FRONT, cx, 80, k == 1);
        continue;
      }
      int sy = 64;
      if (t < .12f) sy -= (int)(240 * (1 - back_out(t / .12f)));
      bool vis = t < 3.84f || ((int)(t * 20) & 1);
      if (vis) res_blit_band(s_band, by, bh, SPR_SHIELD, (k == 0 ? 17 : 303) + shake, sy, k == 1);
    }
    for (int k = 0; k < 2; k++)
      if (g->tele_t[k] > 0) {
        float e = g->tele_t[k] / .2f;
        int q = (int)(256 * (e > .5f ? 2 * (1 - e) : 2 * e)) + 40;
        res_blit_band_scaled(s_band, by, bh, SPR_TELEPORT, sxf(g->tele_x[k]) + shake, sxf(g->tele_y[k]), q, false);
      }
    draw_hud(by, bh, g);
    draw_messages(by, bh, g);
    if (g->fade > 0) ui_dim_band(s_band, by, bh, 0, 0, SCR_W, COURT_H, (int)(256 * (1 - g->fade)));
  }
  if (by + bh > COURT_H) {
    if (g->mode == MODE_2P)
      key_line(by, bh, COURT_H, "P1  ln i x,n,t log   shift act   alpha super", "P2  arrows   OK act   delete super");
    else
      key_line(by, bh, COURT_H, "Arrows move, jump   OK shoot, steal", "Down block   Shift dash   Var super");
  }
}

static void draw_pause(int by, int bh, const Game *g) {
  draw_court(by, bh, g);
  ui_dim_band(s_band, by, bh, 0, 0, SCR_W, SCR_H, 90);
  title_text(by, bh, 30, "GAME PAUSED");
  static const char *O[4] = {"RESUME", "RESTART", "HOW TO PLAY", "MENU"};
  for (int i = 0; i < 4; i++) button(by, bh, 160, 76 + 27 * i, O[i], g->pause_cur == i);
  key_line(by, bh, COURT_H, "Arrows choose   OK select   Back resume", NULL);
}

static void draw_confirm(int by, int bh, const Game *g) {
  draw_court(by, bh, g);
  ui_dim_band(s_band, by, bh, 0, 0, SCR_W, SCR_H, 90);
  title_text(by, bh, 70, "LEAVE THE MATCH?");
  res_blit_band(s_band, by, bh, g->confirm_cur == 0 ? SPR_BTN_ON : SPR_BTN_OFF, 160, 112, false);
  res_blit_band(s_band, by, bh, g->confirm_cur == 1 ? SPR_BTN_ON : SPR_BTN_OFF, 160, 140, false);
  ui_text_stroke(s_band, by, bh, FONT_MID, 160, 102, "NO", g->confirm_cur == 0 ? WHITE : RGB(200, 200, 230), PURPLE, 1, 0);
  ui_text_stroke(s_band, by, bh, FONT_MID, 160, 130, "YES", g->confirm_cur == 1 ? WHITE : RGB(200, 200, 230), PURPLE, 1, 0);
  key_line(by, bh, COURT_H, "Arrows choose   OK select   Back cancel", NULL);
}

/* ---- menus ---- */

static void menu_bg(int by, int bh) { res_blit_band(s_band, by, bh, SPR_TITLE_BG, 0, 0, false); }

static void draw_title(int by, int bh, const Game *g) {
  menu_bg(by, bh);
  res_blit_band(s_band, by, bh, SPR_LOGO, 160, 40, false);
  static const char *O[5] = {"1 PLAYER", "2 PLAYERS", "QUICK MATCH", "HOW TO PLAY", "CREDITS"};
  for (int i = 0; i < 5; i++) button(by, bh, 160, 90 + 26 * i, O[i], g->menu_cur == i);
  key_line(by, bh, 224, "Arrows choose   OK select   Home quit", NULL);
}

static void draw_one(int by, int bh, const Game *g) {
  menu_bg(by, bh);
  res_blit_band(s_band, by, bh, SPR_LOGO, 160, 40, false);
  const char *items[4];
  int n = game_one_items(g, items);
  for (int i = 0; i < n; i++) button(by, bh, 160, 94 + 28 * i, items[i], g->one_cur == i);
  key_line(by, bh, 224, "Arrows choose   OK select   Back menu", NULL);
}

static uint8_t human_super(uint8_t team, uint8_t pick) { return (uint8_t)((pick & 1) + (team >= 15 ? 2 : 0)); }

static void team_panel(int by, int bh, int cx, uint8_t team, int pick, int super_id, const char *who) {
  ui_text_stroke(s_band, by, bh, FONT_SMALL, cx, 26, who, WHITE, PURPLE, 1, 0);
  res_blit_band(s_band, by, bh, SPR_EMB_0 + team, cx, 58, false);
  for (int k = 0; k < 2; k++) {
    int hx = cx - 17 + 34 * k;
    if (pick == k) {
      ui_rect_band(s_band, by, bh, hx - 15, 79, 30, 34, GREEN);
      ui_rect_band(s_band, by, bh, hx - 14, 80, 28, 32, GREEN);
    }
    res_blit_band(s_band, by, bh, SPR_HEAD_0 + 2 * team + k, hx, 96, k == 1);
  }
  if (super_id >= 0) {
    res_blit_band(s_band, by, bh, SPR_SUPER_0 + super_id, cx - 36, 123, false);
    ui_text(s_band, by, bh, FONT_SMALL, cx - 20, 116, super_name((uint8_t)super_id), LIME, -1);
  }
}

static const char *mode_text(const Game *g) {
  static const char *M2[3] = {"P1 VS P2", "P1 + CPU VS P2 + CPU", "P1 + P2 VS CPU"};
  if (g->mode == MODE_2P) return M2[g->match_mode % 3];
  return g->match_mode ? "2 VS 2" : "1 VS 1";
}

static void draw_select(int by, int bh, const Game *g) {
  menu_bg(by, bh);
  title_text(by, bh, 4, g->mode == MODE_TOURNEY ? "TOURNAMENT" : g->mode == MODE_2P ? "2 PLAYERS MATCH" : "RANDOM MATCH");
  bool two = g->mode == MODE_2P;
  team_panel(by, bh, 80, g->team[0], g->pick[0], human_super(g->team[0], g->pick[0]), two ? "P1" : "YOU");
  if (g->mode == MODE_TOURNEY) {
    ui_text_stroke(s_band, by, bh, FONT_SMALL, 240, 26, "16 TEAMS", WHITE, PURPLE, 1, 0);
    res_blit_band(s_band, by, bh, SPR_CUP_GOLD, 240, 76, false);
    ui_text_stroke(s_band, by, bh, FONT_MID, 240, 100, g->difficulty ? "HARD" : "NORMAL", CYAN, PURPLE, 1, 0);
  } else {
    team_panel(by, bh, 240, g->team[1], two ? g->pick[1] : -1, two ? human_super(g->team[1], g->pick[1]) : -1,
               two ? "P2" : "CPU");
  }
  uint8_t rows[6];
  int n = game_rows(g, rows);
  char v[32];
  for (int i = 0; i < n; i++) {
    int cy = 146 + 16 * i;
    if (by >= cy + 10 || by + bh <= cy - 10) continue;
    const char *label = "", *val = v;
    switch (rows[i]) {
      case 0: label = two ? "P1 TEAM" : "TEAM"; snprintf(v, sizeof(v), "TEAM %d", g->team[0] + 1); break;
      case 1: label = two ? "P1 PLAYER" : "PLAYER"; snprintf(v, sizeof(v), "PLAYER %d", g->pick[0] + 1); break;
      case 2: label = "MODE"; val = mode_text(g); break;
      case 3: label = "LEVEL"; val = g->difficulty ? "HARD" : "NORMAL"; break;
      case 4: label = two ? "P2 TEAM" : "CPU"; snprintf(v, sizeof(v), "TEAM %d", g->team[1] + 1); break;
      default: label = "P2 PLAYER"; snprintf(v, sizeof(v), "PLAYER %d", g->pick[1] + 1); break;
    }
    bool sel = g->sel_row == i;
    if (sel) ui_fill_band(s_band, by, bh, 16, cy - 8, 288, 16, RGB(60, 20, 120));
    ui_text(s_band, by, bh, FONT_SMALL, 26, cy - 7, label, sel ? LIME : RGB(190, 190, 225), -1);
    ui_text(s_band, by, bh, FONT_SMALL, 210, cy - 7, val, WHITE, 0);
    if (sel) {
      ui_text(s_band, by, bh, FONT_SMALL, 128, cy - 7, "<", LIME, 0);
      ui_text(s_band, by, bh, FONT_SMALL, 292, cy - 7, ">", LIME, 0);
    }
  }
  key_line(by, bh, 224, "Arrows choose   OK play   Back menu", NULL);
}

/* ---- tournament grid ---- */

static void grid_team(int by, int bh, const Game *g, int spr0, int x, int y, uint8_t t, bool lost) {
  if (t >= BS_TEAMS) {
    ui_rect_band(s_band, by, bh, x - 6, y - 4, 12, 9, RGB(90, 80, 150));
    return;
  }
  res_blit_band(s_band, by, bh, spr0 + t, x, y, false);
  if (lost) ui_dim_band(s_band, by, bh, x - 12, y - 8, 24, 16, 100);
  if (t == g->t_team) ui_rect_band(s_band, by, bh, x - (spr0 == SPR_EMB_S_0 ? 9 : 13), y - (spr0 == SPR_EMB_S_0 ? 6 : 9),
                                   spr0 == SPR_EMB_S_0 ? 18 : 26, spr0 == SPR_EMB_S_0 ? 12 : 18, GREEN);
}

static bool g_lost(const Game *g, int o, int h) {
  int need = o < 8 ? 1 : o < 12 ? 2 : o < 14 ? 3 : 4;
  if (g->t_state < need && g->t_active) return false;
  uint8_t t = g->rounds[o][h];
  if (t >= BS_TEAMS) return false;
  uint8_t w;
  if (o < 8) w = g->rounds[8 + o / 2][o % 2];
  else if (o < 12) w = g->rounds[12 + (o - 8) / 2][o % 2];
  else if (o < 14) w = g->rounds[14][o - 12];
  else w = g->rounds[16][o - 14];
  return w < BS_TEAMS && w != t;
}

static void draw_grid(int by, int bh, const Game *g) {
  menu_bg(by, bh);
  title_text(by, bh, 2, "TOURNAMENT GRID");
  static const char *R[5] = {"ROUND OF 16", "QUARTERFINAL", "SEMIFINAL", "FINAL", ""};
  const char *rn = g->t_state == 3 && g->t_round == 15 ? "3rd PLACE" : R[g->t_state > 4 ? 4 : g->t_state];
  ui_text(s_band, by, bh, FONT_SMALL, 160, 20, rn, LIME, 0);
  uint16_t ln = RGB(120, 100, 200);
  for (int side = 0; side < 2; side++) {
    int dir = side ? -1 : 1, x16 = side ? 306 : 14, x8 = side ? 274 : 46, x4 = side ? 240 : 80;
    for (int k = 0; k < 8; k++) {
      int o = side * 4 + k / 2, y = 44 + 18 * k;
      grid_team(by, bh, g, SPR_EMB_S_0, x16, y, g->rounds[o][k & 1], g_lost(g, o, k & 1));
      ui_fill_band(s_band, by, bh, side ? x16 - 16 : x16 + 8, y, 8, 1, ln);
      if (k & 1) ui_fill_band(s_band, by, bh, x16 + dir * 16 - (side ? 0 : 0), y - 18, 1, 19, ln);
    }
    for (int k = 0; k < 4; k++) {
      int o = 8 + side * 2 + k / 2, y = 53 + 36 * k;
      ui_fill_band(s_band, by, bh, side ? x8 + 8 : x16 + 16, y, side ? x16 - 16 - x8 - 8 : x8 - 8 - x16 - 16, 1, ln);
      grid_team(by, bh, g, SPR_EMB_S_0, x8, y, g->rounds[o][k & 1], g_lost(g, o, k & 1));
      ui_fill_band(s_band, by, bh, side ? x8 - 16 : x8 + 8, y, 8, 1, ln);
      if (k & 1) ui_fill_band(s_band, by, bh, x8 + dir * 16, y - 36, 1, 37, ln);
    }
    for (int k = 0; k < 2; k++) {
      int y = 71 + 72 * k;
      ui_fill_band(s_band, by, bh, side ? x4 + 12 : x8 + 16, y, side ? x8 - 16 - x4 - 12 : x4 - 12 - x8 - 16, 1, ln);
      grid_team(by, bh, g, SPR_EMB_M_0, x4, y, g->rounds[12 + side][k], g_lost(g, 12 + side, k));
    }
    ui_fill_band(s_band, by, bh, side ? x4 - 18 : x4 + 12, 71, 6, 1, ln);
    ui_fill_band(s_band, by, bh, side ? x4 - 18 : x4 + 17, 71, 1, 73, ln);
  }
  res_blit_band(s_band, by, bh, SPR_CUP_GOLD, 160, 58, false);
  ui_text(s_band, by, bh, FONT_SMALL, 160, 80, "FINAL", WHITE, 0);
  grid_team(by, bh, g, SPR_EMB_M_0, 138, 104, g->rounds[14][0], g_lost(g, 14, 0));
  grid_team(by, bh, g, SPR_EMB_M_0, 182, 104, g->rounds[14][1], g_lost(g, 14, 1));
  ui_text(s_band, by, bh, FONT_SMALL, 160, 124, "3rd PLACE", WHITE, 0);
  grid_team(by, bh, g, SPR_EMB_M_0, 138, 148, g->rounds[15][0], g_lost(g, 15, 0));
  grid_team(by, bh, g, SPR_EMB_M_0, 182, 148, g->rounds[15][1], g_lost(g, 15, 1));
  if (g->t_active) {
    ui_text_stroke(s_band, by, bh, FONT_MID, 98, 186, "NEXT", WHITE, PURPLE, 1, 0);
    res_blit_band(s_band, by, bh, SPR_EMB_M_0 + g->t_team, 140, 196, false);
    ui_text_stroke(s_band, by, bh, FONT_MID, 170, 186, "VS", CYAN, PURPLE, 1, 0);
    res_blit_band(s_band, by, bh, SPR_EMB_M_0 + g->t_opp, 200, 196, false);
  }
  key_line(by, bh, 224, "OK play   Back menu", NULL);
}

/* ---- results ---- */

static void draw_result(int by, int bh, const Game *g) {
  menu_bg(by, bh);
  char v[40];
  if (g->result_final) {
    static const char *P[5] = {"1st PLACE!!!", "2nd PLACE!!!", "3rd PLACE!!!", "4th PLACE", "YOU LOST"};
    int pl = g->place >= 1 && g->place <= 5 ? g->place : 5;
    ui_text_stroke(s_band, by, bh, FONT_BIG, 160, 6, P[pl - 1], WHITE, BLACK, 2, 0);
    static const int CX[3] = {160, 106, 214}, CY[3] = {70, 82, 88};
    static const int SR[3][2] = {{16, 0}, {17, 0}, {16, 1}};
    static const int CUP[3] = {SPR_CUP_GOLD, SPR_CUP_SILVER, SPR_CUP_BRONZE};
    for (int k = 0; k < 3; k++) {
      uint8_t t = g->rounds[SR[k][0]][SR[k][1]];
      res_blit_band(s_band, by, bh, SPR_SUPER_BG, CX[k], CY[k], false);
      if (t < BS_TEAMS) res_blit_band(s_band, by, bh, SPR_EMB_M_0 + t, CX[k], CY[k], false);
      res_blit_band(s_band, by, bh, CUP[k], CX[k], CY[k] + 40, false);
      if (t == g->t_team) ui_rect_band(s_band, by, bh, CX[k] - 20, CY[k] - 20, 40, 80, GREEN);
    }
    snprintf(v, sizeof(v), "TOTAL SCORE:  %lu", (unsigned long)g->t_scores);
    ui_text_stroke(s_band, by, bh, FONT_MID, 160, 168, v, WHITE, BLACK, 1, 0);
    snprintf(v, sizeof(v), "BEST SCORE:  %lu", (unsigned long)g->save.best_total);
    ui_text_stroke(s_band, by, bh, FONT_MID, 160, 190, v, LIME, BLACK, 1, 0);
    key_line(by, bh, 224, "OK menu", NULL);
    return;
  }
  bool won = g->score[0] > g->score[1];
  const char *t = won ? "YOU WON!!!" : "YOU LOST";
  if (g->mode == MODE_2P && g->match_mode != 2) t = won ? "P1 WON!!!" : "P2 WON!!!";
  ui_text_stroke(s_band, by, bh, FONT_BIG, 160, 8, t, won ? WHITE : RGB(255, 140, 140), BLACK, 2, 0);
  res_blit_band(s_band, by, bh, SPR_EMB_0 + g->team[0], 70, 80, false);
  res_blit_band(s_band, by, bh, SPR_EMB_0 + g->team[1], 250, 80, false);
  snprintf(v, sizeof(v), "%u : %u", g->score[0], g->score[1]);
  ui_text_stroke(s_band, by, bh, FONT_SCORE, 160, 68, v, ORANGE, BLACK, 1, 0);
  if (g->mode == MODE_TOURNEY) {
    snprintf(v, sizeof(v), "SCORE:  %lu", (unsigned long)g->match_score);
    ui_text_stroke(s_band, by, bh, FONT_MID, 160, 130, v, WHITE, BLACK, 1, 0);
    snprintf(v, sizeof(v), "TOTAL SCORE:  %lu", (unsigned long)g->t_scores);
    ui_text_stroke(s_band, by, bh, FONT_MID, 160, 154, v, LIME, BLACK, 1, 0);
    key_line(by, bh, 224, "OK continue", NULL);
  } else {
    button(by, bh, 160, 150, "RESTART", g->menu_cur == 0);
    button(by, bh, 160, 178, "MENU", g->menu_cur == 1);
    key_line(by, bh, 224, "Arrows choose   OK select   Back menu", NULL);
  }
}

static void draw_howto(int by, int bh, const Game *g) {
  (void)g;
  menu_bg(by, bh);
  ui_dim_band(s_band, by, bh, 4, 6, 312, 212, 110);
  title_text(by, bh, 10, "HOW TO PLAY");
  static const char *L[] = {
    "Score more than the other team.",
    "Arrows move.  Up jumps.",
    "OK shoots with the ball, steals without it.",
    "Jump and shoot. Near the hoop, it's a dunk.",
    "Down blocks, or fakes a shot with the ball.",
    "Shift or a double tap dashes.",
    "Var uses your super once its ball is full.",
    "2 players   P1  ln i x,n,t log, shift, alpha",
    "P2  arrows, OK, delete",
  };
  for (int i = 0; i < (int)(sizeof(L) / sizeof(L[0])); i++)
    ui_text(s_band, by, bh, FONT_SMALL, 160, 40 + 19 * i, L[i], i >= 7 ? CYAN : WHITE, 0);
  key_line(by, bh, 224, "OK back", NULL);
}

static void draw_credits(int by, int bh, const Game *g) {
  (void)g;
  menu_bg(by, bh);
  ui_dim_band(s_band, by, bh, 4, 6, 312, 212, 110);
  title_text(by, bh, 10, "CREDITS");
  static const char *L[] = {
    "Inspired by Basketball Stars by Madpuffers.",
    "Not affiliated with them.",
    "",
    "Pictures from the original game.",
    "Fonts Impact and CF Crack and Bold.",
  };
  for (int i = 0; i < (int)(sizeof(L) / sizeof(L[0])); i++)
    ui_text(s_band, by, bh, FONT_SMALL, 160, 50 + 20 * i, L[i], WHITE, 0);
  ui_text_stroke(s_band, by, bh, FONT_MID, 160, 170, "Made as part of NumPlay", LIME, PURPLE, 1, 0);
  key_line(by, bh, 224, "OK back", NULL);
}

void draw_frame(const Game *g) {
  for (int by = 0; by < SCR_H; by += BAND_H) {
    switch (g->screen) {
      case SCR_TITLE: draw_title(by, BAND_H, g); break;
      case SCR_ONE: draw_one(by, BAND_H, g); break;
      case SCR_SELECT: draw_select(by, BAND_H, g); break;
      case SCR_GRID: draw_grid(by, BAND_H, g); break;
      case SCR_PLAY: draw_court(by, BAND_H, g); break;
      case SCR_PAUSE: draw_pause(by, BAND_H, g); break;
      case SCR_CONFIRM: draw_confirm(by, BAND_H, g); break;
      case SCR_RESULT: draw_result(by, BAND_H, g); break;
      case SCR_HOWTO: draw_howto(by, BAND_H, g); break;
      default: draw_credits(by, BAND_H, g); break;
    }
    plat_push_rect(0, by, SCR_W, BAND_H, s_band);
  }
}
