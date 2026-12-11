#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")
#endif
/* The Light World (rooms.h): Kris's house, the drive to school, Alphys's class, Susie in the hall, the
 * supply closet. Each cutscene is the original's event object (obj_krisroom, obj_carcutscene,
 * obj_schoollobbycutscene, obj_classscene, obj_darkdoor, obj_insideclosetcutscene) as a protothread, its
 * texts its own, its timings its alarms'. */
#include <math.h>
#include <string.h>
#include "battle.h"
#include "cut.h"
#include "event.h"
#include "gfx.h"
#include "game.h"
#include "gmtexts.h"
#include "plat.h"
#include "rooms.h"
#include "text.h"
#include "world.h"

enum {
  EV_KRISROOM = EV_LW_FIRST, EV_CAR, EV_LOBBY_TORIEL, EV_CLASS, EV_LOBBY_SUSIE, EV_DARKDOOR, EV_CLOSET, EV_CLASS2,
  EV_LOBBY_HALL, EV_LOBBY_GUARD, EV_TEM
};

static struct { int32_t x, y; int dx, dy, t; } pan;
/* the school's cutscenes' own (their con, type...), for the room they're in */
#define NPAPER 24
static struct {
  int con, type, scon, ran, teast, tsouth, guard, dex;
  int px, py;                          /* Kris last frame (obj_mainchara's px, py: how far he went) */
  int fade_a, fade_sp;                 /* obj_fadeout over everything (1/1000) */
  int open, siner;                     /* the closet door's light (obj_darkdoor's open) */
  float xsin, rate, rate_alpha;
  int bgdraw, grav;
  int egcon, tem_talked;
  int papeshake, papefall, papegrey, papetimer, papei;
  struct { int16_t x, y, x0, y0, ang, img; int32_t vs, fy; uint16_t blend; bool fly; } pape[NPAPER];
  int npape;
} L;

/* a thing showing a sprite (scr_marker), image_speed in 1/16 frames */
static Obj *marker(uint16_t spr, int x, int y, int ispd, int name) {
  Obj *o = obj_new(spr, x, y);
  o->ispd = ispd, o->name = (uint8_t)name;
  return o;
}

static void people_gone(uint16_t obj);
static Obj *thing(int obj, int x, int y, int w, int h, int name);

void lw_setup(int room) {
  Inst in;
  memset(&L, 0, sizeof L);
  pan.t = 0;
  switch (room) {
    case room_krisroom: {
      Obj *w = marker(spr_housewindow, 140, 40, 0, ACT_PROP);
      w->img = plot() > 0 ? FX : 0;
      Obj *b = marker(spr_bedsheet, 232, 100, 0, ACT_PROP2);
      b->img = plot() > 0 ? FX : 0;
      if (plot() == 0) {
        marker(spr_toriel_rt, 151, 97, FX / 4, ACT_TORIEL);
        pl.dir = DIR_LEFT;
        room_queue_event(EV_KRISROOM);
      }
      break;
    }
    case room_town_krisyard:
      if (plot() == 1) {
        people_gone(obj_npc_sign);   /* (the car parked by the house: obj_carcutscene's create) */
        marker(spr_toriel_lt, 195, 240, 0, ACT_TORIEL);
        marker(spr_torcar_d, 131, 240, 0, ACT_PROP);
        room_queue_event(EV_CAR);
      }
      break;
    case room_schoollobby:
      if (plot() < 2) {
        /* (Kris in Toriel's hand: she walks him in from the doors) */
        Obj *t = marker(spr_toriel_handhold_u, 460, 360, FX / 5, ACT_TORIEL);
        t->vs = -2 * FX, t->flags |= OF_FRONT;
        pl.hidden = true, pl.frozen = true;
        room_queue_event(EV_LOBBY_TORIEL);
      } else if (plot() == 3) {
        int x = 110, y = 200;
        world_marker(obj_markerB, &x, &y);
        pl.x = x, pl.y = y, pl.hidden = true, pl.frozen = true;
        marker(spr_krisd, x, y, 0, ACT_K);
        marker(spr_susier_plain, 240, 192, 0, ACT_SUSIE);
        for (int i = 0; i < MAX_OBJS; i++)
          if (!(objs[i].flags & OF_GONE) && objs[i].obj == obj_doorA) obj_free(&objs[i]);
        thing(obj_solidblock, 110, 200, 20, 20, 0);
        room_queue_event(EV_LOBBY_SUSIE);
      }
      break;
    case room_alphysclass: {
      g_signal_obj = -1;
      for (int k = 0; world_inst(obj_schooldesk, k, &in); k++) marker(spr_classdesk, in.x, in.y, 0, 0);
      if (world_inst(obj_alphysdesk, 0, &in)) marker(spr_alphysdesk, in.x, in.y, 0, 0);
      Obj *d = marker(spr_classdoor, 236, 26, 0, ACT_DOOR);
      if (plot() >= 3) {
        d->flags |= OF_BACK;
        people_gone(obj_npc_facing);
        thing(obj_doorB, 242, 48, 20, 20, 0);
        break;
      }
      if (world_inst(obj_tem_school, 0, &in)) {
        Obj *t = obj_new(spr_tem_sit, in.x, in.y);
        t->flags |= OF_TALK | OF_SOLID, t->event = EV_TEM, t->obj = obj_tem_school;
        t->sprs[0] = spr_tem_sit, t->sprs[1] = spr_tem_sit_r, t->sprs[2] = spr_tem_sit, t->sprs[3] = spr_tem_sit_l;
        obj_set_box(t, 0, 14, 27, 14);
      }
      if (plot() < 2) {
        marker(spr_alphysd, 50, 50, 0, ACT_ALPHYS);
        pl.x = 240, pl.y = 30, pl.dir = DIR_DOWN, pl.frozen = true;
        room_queue_event(EV_CLASS);
      } else {
        /* (back in class at con 10: the original's state then) */
        thing(obj_readable_room1, 244, 51, 20, 20, 0);
        room_add_npc(obj_npc_facing, 50, 50);
        thing(obj_solidblock, 236, 52, 40, 20, ACT_DOOR2);
        d->flags |= OF_BACK;
        L.con = 11;
      }
      break;
    }
    case room_schooldoor:
      marker(spr_darkdoor, 288, 62, 0, ACT_DOOR);
      if (plot() < 5) {
        pl.hidden = true, pl.frozen = true;
        marker(spr_krisu, 290, 198, FX / 5, ACT_K)->vs = -FX;
        marker(spr_susieu, 310, 190, FX / 5, ACT_SUSIE)->vs = -FX;
        room_queue_event(EV_DARKDOOR);
      } else {
        thing(obj_solidblock, 280, 100, 80, 20, 0);
      }
      break;
    case room_insidecloset:
      if (plot() >= 6) break;
      /* the papers on the floor (obj_fallpaper), darker away from the door */
      for (int k = 0; k < NPAPER && world_inst(obj_fallpaper, k, &in); k++) {
        int ax = (in.x - 30) * 255 / 260;
        ax = ax > 255 ? 255 : ax;
        int v = 255 - ax;
        L.pape[k].x = L.pape[k].x0 = (int16_t)in.x, L.pape[k].y = L.pape[k].y0 = (int16_t)(in.y + 10);
        L.pape[k].ang = (int16_t)((int)(rnd() % 15) - (int)(rnd() % 15));
        L.pape[k].blend = (uint16_t)((v >> 3) << 11 | (v >> 2) << 5 | (v >> 3));
        L.npape = k + 1;
      }
      marker(spr_susier_plain, 148, 80, 0, ACT_SUSIE);
      pl.dir = DIR_RIGHT, pl.frozen = true;
      L.px = pl.x;
      room_queue_event(EV_CLOSET);
      break;
    default: break;
  }
}


/* obj_krisroom: Toriel wakes Kris up */
static int ev_krisroom(Ev *c) {
  Obj *t = obj_get(ACT_TORIEL);
  EV_BEGIN;
  TALKF(FC_TORIEL, 1, obj_krisroom_slash_Create_0_gml_21_0, obj_krisroom_slash_Create_0_gml_22_0);
  t->spr = spr_toriel_u, t->img = 0, t->ispd = FX / 4, t->vs = -2 * FX;
  WAIT(20);
  t->img = 0, t->ispd = 0, t->vs = 0;
  WAIT(10);
  t->spr = spr_toriel_windowopen, t->ispd = FX / 4;
  obj_get(ACT_PROP)->img = FX;
  WAIT(10);
  t->ispd = 0;
  WAIT(20);
  t->spr = spr_toriel_d, t->img = 0, t->ispd = FX / 4, t->vs = 2 * FX;
  WAIT(20);
  t->img = 0, t->ispd = 0, t->vs = 0;
  WAIT(20);
  t->spr = spr_toriel_rt;
  WAIT(20);
  t->ispd = FX / 4;
  TALKF(FC_TORIEL, 0, obj_krisroom_slash_Step_0_gml_92_0);
  t->img = 0, t->spr = spr_toriel_d, t->ispd = FX / 4, t->vs = 3 * FX;
  WAIT(90);
  obj_free(t);
  obj_get(ACT_PROP2)->img = FX;
  WAIT(40);
  /* Kris gets up and walks out of bed, to the left (faster with X held) */
  c->v[0] = (g_held & K_X) ? 4 : 1;
  c->v[1] = (g_held & K_X) ? 10 : 40;
  pl.spr = spr_krisl;
  for (c->v[2] = 0; c->v[2] < c->v[1]; c->v[2]++) {
    pl.x -= c->v[0];
    pl.img = (c->v[2] / 4) % 4;
    WAIT(1);
  }
  pl.spr = 0, pl.img = 0, pl.dir = DIR_LEFT;
  WAIT((g_held & K_X) ? 5 : 20);
  pl.dir = DIR_DOWN;
  if (plot() < 1) set_plot(1);
  EV_END;
}

/* ---------------------------------------------------------------- the drive to school (obj_carcutscene) */
/* scr_pan: the view moves (dx, dy) a frame (1/16 unit) for t frames */
static void pan_start(int dx, int dy, int t) {
  cam_locked = true;
  pan.x = cam_x * FX, pan.y = cam_y * FX, pan.dx = dx, pan.dy = dy, pan.t = t;
}
static void view_at(int x, int y) {
  cam_locked = true, cam_x = x, cam_y = y;
  pan.t = 0;
}
/* Toriel's words on the way (typer 8: a letter every two frames, no box, a shadow behind) and the dark
 * that comes down under them (obj_fadeout at depth 4000) */
static bool car_text;
static int under_fade;           /* 0..100 */
static void car_text_start(void) {
  Writer *w = scene_writer();
  writer_start(w, 40, 20, 33);
  w->rate = 2, w->skippable = false;
  writer_add(w, str(obj_carcutscene_slash_Alarm_5_gml_2_0));
  writer_add(w, str(obj_carcutscene_slash_Alarm_5_gml_3_0));
  writer_add(w, str(obj_carcutscene_slash_Alarm_5_gml_4_0));
  writer_add(w, str(obj_carcutscene_slash_Alarm_5_gml_5_0));
  car_text = true;
}

static void fade_set(int a1000, uint16_t col);
static bool idle(void) { return !event_running() && !text_active() && !world_fading() && !pl.frozen; }

/* type 3 (obj_schoollobbycutscene): Susie ahead of Kris to the north hall; the lobby's other ways shut */
static void lobby_hall_step(void) {
  Obj *s = obj_find(ACT_SUSIE);
  int px = pl.x - L.px, py = pl.y - L.py;
  L.px = pl.x, L.py = pl.y;
  if (!s) return;
  if (L.scon == 1) {
    if (s->x < 448 * FX) {
      s->hs = 3 * FX, s->ispd = FX / 5;
      if (px > 3) L.ran++, s->hs = (px + 1) * FX, s->ispd = FX * 2 / 5;
    } else {
      s->x = 450 * FX, s->spr = spr_susiel, s->hs = 0, s->img = 0, s->ispd = 0;
      L.scon = 2;
    }
  }
  if (L.scon == 2 && pl.x >= 404) L.scon = 3;
  if (L.scon == 3) {
    s->spr = spr_susieu, s->ispd = FX / 5, s->vs = -3 * FX;
    if (py < -3) L.ran++, s->vs = (py - 1) * FX, s->ispd = FX * 2 / 5;
    if (s->y <= 42 * FX) s->spr = spr_susied, s->hs = s->vs = 0, s->img = 0, s->ispd = 0, L.scon = 4;
  }
  if (L.scon == 4 && pl.y <= 80 && idle()) L.scon = 5, room_queue_event(EV_LOBBY_HALL);
  if (pl.x >= 560 && idle()) pl.x = 558, L.guard = 1, room_queue_event(EV_LOBBY_GUARD);
  if (pl.y >= 300 && idle()) pl.y = 298, L.guard = 2, room_queue_event(EV_LOBBY_GUARD);
}

/* obj_insideclosetcutscene's step: Susie's walks, the left wall's words, the papers, the fall */
static void closet_step(void) {
  Obj *s = obj_find(ACT_SUSIE), *k = obj_find(ACT_K);
  int px = pl.x - L.px;
  L.px = pl.x;
  if (plot() < 6 && idle() && pl.x <= 70) {
    pl.x = 71, L.dex = 1;
    say_list(FC_SUSIE, 7, (const int[]){obj_insideclosetcutscene_slash_Step_0_gml_45_0, -1});
  }
  if (L.dex && !text_active()) L.dex = 0, pl.dir = DIR_RIGHT;
  if (s && (L.con == 1 || L.con == 4 || L.con == 7)) {
    int stop = L.con == 1 ? 310 : L.con == 4 ? 490 : 670;
    s->hs = (px >= 3 ? px : 3) * FX;
    if (s->x >= stop * FX) {
      s->hs = 0, s->img = 0, s->ispd = 0, s->spr = L.con == 1 ? spr_susieu : spr_susier;
      L.con++;
    }
  }
  if ((L.con == 2 || L.con == 5 || L.con == 8) && pl.x >= (L.con == 2 ? 270 : L.con == 5 ? 450 : 630) && idle()) {
    L.con++;
    room_queue_event(EV_CLOSET);
  }
  for (int i = 0; i < L.npape; i++) {
    if (L.papeshake && !L.pape[i].fly)
      L.pape[i].x = (int16_t)(L.pape[i].x0 + (int)(rnd() % 2)), L.pape[i].y = (int16_t)(L.pape[i].y0 + (int)(rnd() % 2));
    if (L.pape[i].fly) {
      L.pape[i].fy += L.pape[i].vs, L.pape[i].vs += FX / 2;
      L.pape[i].y = (int16_t)(L.pape[i].y0 + L.pape[i].fy / FX);
      L.pape[i].img++;
    }
  }
  if (L.papefall && ++L.papetimer >= 3 && L.papei < L.npape) {
    L.pape[L.papei].fly = true, L.pape[L.papei].vs = FX;
    L.papetimer = 0, L.papei++;
  }
  if (L.grav) {
    if (s) s->vs += FX / 2;
    if (k) k->vs += FX / 2;
  }
  if (L.bgdraw) {
    L.rate *= 0.9523809523809523f;
    if (L.rate <= 0.01f) L.rate = 0;
    L.rate_alpha -= 0.02f;
  }
}

void lw_step(void) {
  if (pan.t > 0) {
    pan.x += pan.dx, pan.y += pan.dy, pan.t--;
    cam_x = pan.x / FX, cam_y = pan.y / FX;
  }
  if (car_text && !writer_update(scene_writer(), 0, 0)) car_text = false;
  if (L.fade_sp) {
    L.fade_a = min_i(L.fade_a + L.fade_sp, 1000);
    fade_set(L.fade_a, C_BLACK);
  }
  switch (g_room) {
    case room_alphysclass:
      if (L.con == 11 && g_signal_obj == obj_classscene && g_signal_con == 20 && !text_active() && !event_running()) {
        g_signal_obj = -1, L.con = 21;
        room_queue_event(EV_CLASS2);
      }
      break;
    case room_schoollobby:
      if (L.type == 3) lobby_hall_step();
      break;
    case room_schooldoor:
      if (L.open) {
        L.xsin += 0.01f;
        if (L.xsin > 1) L.xsin = 1;
        L.siner++;
      }
      break;
    case room_insidecloset: closet_step(); break;
    default: break;
  }
}

/* what the school's rooms draw on their floor: the papers, the light from the closet door */
void lw_draw_under(void) {
  int sx = cam_x, sy = cam_y;
  for (int i = 0; i < L.npape; i++) {
    uint16_t c = L.papegrey ? 0x8410 : L.pape[i].blend;
    if (L.pape[i].fly)
      gfx_sprite_ex_blend(spr_paperfly, (L.pape[i].img / 2) % 3, L.pape[i].x - sx, L.pape[i].y - sy, 256, 256, 0, c, 255);
    else
      gfx_sprite_ex_blend(spr_papersit, 0, L.pape[i].x - sx, L.pape[i].y - sy, 256, 256, L.pape[i].ang * 256 / 360 & 255,
                          c, 255);
  }
  if (L.open) {
    Obj *d = obj_find(ACT_DOOR);
    if (!d) return;
    float amt = sinf((float)L.siner / 16.f) * 0.1f;
    int x = d->x / FX - sx, y = d->y / FX - sy, w = spr_w(spr_darkdoor), h = spr_h(spr_darkdoor);
    gfx_sprite(bg_darkdoor_open, 0, -sx, -sy, 0, (uint8_t)clamp_i((int)((L.xsin + amt) * 255), 0, 255));
    uint8_t a = (uint8_t)clamp_i((int)(L.xsin * (amt + 0.2f) * 255), 0, 255);
    for (int i = 1; i < 6; i++) gfx_sprite_ex(spr_darkdoor, 2, x, y + h, 256, (int)((3.f / i + amt) * 256), 0, 0, a);
    for (int m = 3; m >= 2; m--) {
      float sc = 1 + amt * m;
      gfx_sprite_ex(spr_darkdoor, 2, x - (int)(amt * w * m / 2), y - (int)(amt * h * m), (int)(sc * 256), (int)(sc * 256),
                    0, 0, a);
    }
  }
}

void lw_draw(void) {
  if (under_fade) gfx_rect(0, 0, SCREEN_W, SCREEN_H, C_BLACK, (uint8_t)min_i(255, under_fade * 255 / 100));
  if (car_text) {
    const Writer *w = scene_writer();
    int x1 = w->x + 33 * 8, y1 = w->y + writer_lines(w) * 18;
    for (int i = 1; i <= 6; i++)
      gfx_rect(w->x - 10 - i, w->y - 10 - i, x1 - w->x + 20 + 2 * i, y1 - w->y + 25 + 2 * i, C_BLACK, 38);
    writer_draw(w);
  }
  /* the two of them falling, far away (obj_insideclosetcutscene's draw) */
  if (L.bgdraw && L.rate > 0 && L.rate_alpha > 0)
    gfx_sprite_ex(spr_krisandsusie_fall, 0, 160, (int)(200 - L.rate * 84), (int)(L.rate * 256), (int)(L.rate * 256), 0, 0,
                  (uint8_t)clamp_i((int)(L.rate_alpha * 255), 0, 255));
}

/* a fade over everything, toward col (obj_fadeout: alpha + sp a frame, in 1/1000) or from it (obj_persistentfadein) */
static void fade_set(int a1000, uint16_t col) {
  g_fade_col = col;
  g_fade = (uint8_t)clamp_i(a1000 * 255 / 1000, 0, 255);
}

static void people_gone(uint16_t obj) {
  for (int i = 0; i < MAX_OBJS; i++)
    if (!(objs[i].flags & OF_GONE) && objs[i].obj == obj) obj_free(&objs[i]);
}

/* a room of the drive: Kris and Toriel are in the car, the view where the original puts it */
static Obj *drive_room(int room, int vx, int vy) {
  world_enter(room, 0, 0, DIR_DOWN);
  pl.frozen = true, pl.hidden = true;
  people_gone(obj_npc_room);
  view_at(vx, vy);
  return NULL;
}

static Obj *car_at(int x, int y, uint16_t spr, int hs, int vs) {
  Obj *car = marker(spr, x, y, FX / 4, ACT_PROP);
  car->hs = hs, car->vs = vs;
  return car;
}

/* Kris, moved by the cutscene: (dx, dy) a frame for n frames, his frame every k frames */
#define KRIS_GO(S, dx, dy, n, k)                                   \
  do {                                                               \
    pl.spr = (S);                                                    \
    for (c->v[0] = 0; c->v[0] < (n); c->v[0]++) {                    \
      pl.x += (dx), pl.y += (dy), pl.img = (c->v[0] / (k)) % 4;      \
      WAIT(1);                                                       \
    }                                                                \
  } while (0)

/* waves as the car goes by (carcon) */
static void wave(int name, uint16_t spr) {
  Obj *o = obj_find(name);
  if (o && o->spr != spr) o->spr = spr, o->img = 0, o->ispd = FX / 5;
}

static int ev_car(Ev *c) {
  Obj *t = obj_get(ACT_TORIEL), *car = obj_get(ACT_PROP);
  EV_BEGIN;
  pl.frozen = true;
  t->flags |= OF_BACK, car->flags |= OF_BACK;   /* (depths 400000 and 500000) */
  people_gone(obj_npc_sign);
  WAIT(30);
  cam_locked = true;
  t->spr = spr_toriel_u;
  text_side(0);
  TALKF(FC_TORIEL, 2, obj_carcutscene_slash_Step_0_gml_17_0);
  /* con 3: Kris walks left, the view down */
  t->img = 0, t->ispd = 0;
  pan_start(0, FX, 60);
  KRIS_GO(spr_krisl, -1, 0, 20, 4);
  car_text_start();                                  /* (alarm 5) */
  KRIS_GO(spr_krisl, -1, 0, 20, 4);
  t->spr = spr_toriel_l;
  KRIS_GO(spr_krisd, 0, 1, 60, 5);
  pl.spr = spr_krisr, pl.img = 0;
  WAIT(40);
  /* con 9: into the car */
  car->flags = (uint16_t)((car->flags & ~OF_BACK) | OF_FRONT);   /* (depth 6000) */
  t->hs = -FX, t->ispd = FX / 5;
  KRIS_GO(spr_krisr, 1, 0, 32, 5);
  c->v[2] = car->x / FX - pl.x, c->v[3] = car->y / FX - pl.y;     /* ckx, cky */
  c->v[4] = (car->x - t->x) / FX, c->v[5] = (car->y - t->y) / FX; /* ctx, cty */
  t->flags |= OF_HIDDEN, pl.hidden = true;
  WAIT(30);
  /* con 13: backs out, stops, drives off down the road */
  car->spr = spr_torcar_l, car->hs = FX, car->ispd = FX / 4;
  WAIT(80);
  car->hs = 0, car->ispd = 0, car->img = 0;
  WAIT(30);
  car->hs = -FX, car->ispd = FX / 4;
  WAIT(80);
  pan_start(0, FX / 2, 100);
  car->spr = spr_torcar_d, car->hs = 0, car->vs = 2 * FX;
  for (c->v[0] = 0; c->v[0] < 190; c->v[0]++) {
    under_fade = min_i(100, c->v[0] + 1);
    WAIT(1);
  }
  for (c->v[0] = 0; c->v[0] < 45; c->v[0]++) {
    fade_set((c->v[0] + 1) * 25, C_WHITE);
    WAIT(1);
  }
  /* con 23: town, north (the writer's gone) */
  car_text = false, under_fade = 0;
  drive_room(room_town_north, 180, 0);
  pan_start(5 * FX / 2, 0, 900);
  car_at(390, 0, spr_torcar_d, 0, 3 * FX);
  marker(spr_npc_catty, 486, 68, 0, ACT_NPC1);
  marker(spr_npc_cattydad, 574, 64, 0, ACT_NPC2);
  marker(spr_npc_bratty, 744, 174, 0, ACT_NPC3);
  marker(spr_npc_froggit, 800, 114, FX / 5, ACT_NPC4);
  for (c->v[0] = 0; c->v[0] < 46 + 80 + 30; c->v[0]++) {
    fade_set(1000 - (c->v[0] + 1) * 80, C_WHITE);
    if (c->v[0] == 46) car->spr = spr_torcar_r, car->vs = 0, car->hs = 3 * FX;
    if (c->v[0] == 126) car->spr = spr_torcar_d, car->hs = 0, car->vs = 3 * FX;
    if (c->v[0] >= 126) fade_set((c->v[0] - 125) * 80, C_BLACK);
    if (car->y >= 100 * FX) wave(ACT_NPC1, spr_npc_catty_wave);
    if (car->x >= 550 * FX) wave(ACT_NPC2, spr_npc_cattydad_wave);
    WAIT(1);
  }
  /* con 140: town, south */
  drive_room(room_town_south, 660, 0);
  people_gone(obj_npc_facing);
  pan_start(2 * FX, 0, 300);
  car_at(810, 0, spr_torcar_d, 0, 3 * FX);
  marker(spr_npc_qc_stand, 764, 85, 0, ACT_NPC1);
  marker(spr_undyne_dt, 905, 80, 0, ACT_NPC2);
  marker(spr_npc_politicsbear, 710, 82, 0, ACT_NPC3);
  for (c->v[0] = 0; c->v[0] < 46 + 86 + 30; c->v[0]++) {
    fade_set(1000 - (c->v[0] + 1) * 80, C_BLACK);
    if (c->v[0] == 46) car->spr = spr_torcar_r, car->vs = 0, car->hs = 3 * FX;
    if (c->v[0] >= 132) fade_set((c->v[0] - 131) * 80, C_BLACK);
    if (car->y >= 100 * FX) wave(ACT_NPC1, spr_npc_qc_wave), wave(ACT_NPC2, spr_undyne_d_wave);
    WAIT(1);
  }
  /* con 161: the school */
  drive_room(room_town_school, 0, world_room_info()->h - 240);
  pan_start(FX, 0, 100);
  car_at(0, 220, spr_torcar_r, 2 * FX, 0);
  for (c->v[0] = 0; c->v[0] < 120; c->v[0]++) {
    fade_set(1000 - (c->v[0] + 1) * 80, C_BLACK);
    WAIT(1);
  }
  car->spr = spr_torcar_u, car->hs = 0, car->vs = -2 * FX;
  WAIT(30);
  car->vs = 0, car->ispd = 0, car->img = 0;
  WAIT(30 + 15);
  /* con 39: out they get (each where the other got in) */
  pan_start(FX, -FX / 3, 100);
  car->flags |= OF_FRONT;
  pl.x = car->x / FX - c->v[4] + 10, pl.y = car->y / FX - c->v[5], pl.hidden = false;
  t = marker(spr_toriel_l, car->x / FX - c->v[2], car->y / FX - c->v[3], FX / 5, ACT_TORIEL);
  t->hs = -FX;
  KRIS_GO(spr_krisr, 1, 0, 30, 5);
  car->flags = (uint16_t)((car->flags & ~OF_FRONT) | OF_BACK);
  pl.spr = spr_krisd, pl.img = 0;
  t->hs = 0, t->vs = 2 * FX, t->spr = spr_toriel_d, t->ispd = FX / 4;
  WAIT(15);
  t->spr = spr_toriel_r, t->vs = 0, t->hs = 2 * FX;
  WAIT(51);
  pl.spr = spr_krisr;
  t->hs = 0, t->vs = -2 * FX, t->spr = spr_toriel_u;
  WAIT(22);
  t->vs = 0, t->spr = spr_toriel_l, t->ispd = 0, t->img = 0;
  WAIT(30);
  pl.hidden = true;
  t->spr = spr_toriel_handhold_r;
  WAIT(30);
  t->hs = FX, t->ispd = FX / 10;
  WAIT(44);
  pan_start(0, -FX / 2, 999);
  t->vs = -FX / 4, t->hs = 0, t->spr = spr_toriel_handhold_u;
  for (c->v[0] = 0; c->v[0] < 40; c->v[0]++) {
    fade_set((c->v[0] + 1) * 30, C_BLACK);
    WAIT(1);
  }
  pan.t = 0;
  pl.frozen = false, pl.spr = 0;
  world_enter_marker(room_schoollobby, 1);
  world_fade_in();
  EV_END;
}

/* ---------------------------------------------------------------- the school */
/* a fade over everything toward black, sp (1/1000) a frame, as obj_fadeout (the cutscene goes on under it) */
static void fade_out(int sp) { L.fade_sp = sp, L.fade_a = 0; }

/* the box with the original's typer that can't be hurried (skippable = 0) */
static void say_noskip(int fc, int fe, int id) {
  static char buf[160];
  buf[0] = '\\', buf[1] = 's', buf[2] = '0';
  strncpy(buf + 3, str((uint16_t)id), sizeof buf - 4);
  buf[sizeof buf - 1] = 0;
  text_clear();
  text_face(fc, fe);
  text_add(buf);
  text_open();
}

/* a door, readable or solid a cutscene makes (instance_create of obj_doorB, obj_readable_room1, obj_solidblock) */
static Obj *thing(int obj, int x, int y, int w, int h, int name) {
  Obj *o = obj_new(0xFFFF, x, y);
  o->flags |= OF_HIDDEN, o->obj = (uint16_t)obj, o->name = (uint8_t)name;
  obj_set_box(o, 0, 0, w, h);
  if (obj == obj_solidblock) o->flags |= OF_SOLID;
  else if (obj == obj_readable_room1) o->flags |= OF_TALK, o->event = EV_READ;
  else o->flags |= OF_TOUCH, o->event = EV_DOOR;
  return o;
}

/* obj_schoollobbycutscene (type 1), the morning: Toriel walks Kris to class */
static int ev_lobby_toriel(Ev *c) {
  Obj *t = act(ACT_TORIEL), *k = obj_find(ACT_K);
  EV_BEGIN;
  pl.frozen = true;
  WAIT(2);   /* (alarm 5: the view lets go of Kris, up 40, and on up) */
  view_at(cam_x, cam_y - 40);
  pan_start(0, -FX, 20);
  WAIT(83);
  t->vs = 0, t->img = 0, t->ispd = 0;
  WAIT(40);
  t->spr = spr_toriel_hug;
  WAIT(20);
  t->ispd = FX / 5;
  WAIT(10);
  t->ispd = 0, t->img = 2 * FX;
  WAIT(50);
  t->ispd = -FX / 5;
  WAIT(10);
  t->img = 0, t->ispd = 0, t->spr = spr_toriel_d;
  marker(spr_krisu, t->x / FX + 4, t->y / FX + 21, 0, ACT_K);
  WAIT(20);
  t->spr = spr_toriel_l;
  pan_start(-3 * FX, 0, 118);
  k->spr = spr_krisl, k->hs = -3 * FX, k->ispd = FX / 4;
  WAIT(30);
  t->spr = spr_toriel_r, t->hs = 2 * FX, t->ispd = FX / 5;
  WAIT(78);
  fade_out(20);
  WAIT(10);
  k->hs = 0, k->spr = spr_krisu, k->vs = -FX / 2;
  WAIT(41);
  pan.t = 0, L.fade_sp = 0;
  world_enter_marker(room_alphysclass, 0);
  world_fade_in();
  EV_END;
}

/* obj_classscene: late for Alphys's class; Kris walks about until he asks Noelle to be his partner */
static int ev_class(Ev *c) {
  Obj *a = act(ACT_ALPHYS), *d = act(ACT_DOOR);
  EV_BEGIN;
  pl.frozen = true;
  WAIT(30);
  TALKF(FC_ALPHYS, 0, obj_classscene_slash_Step_0_gml_14_0);
  d->img = FX, a->spr = spr_alphysr;
  WAIT(30);
  pl.spr = spr_krisd;
  pl_speed(0, 2 * FX, FX / 5);
  WAIT(10);
  pl_halt();
  d->img = 0;
  WAIT(30);
  TALKF(FC_ALPHYS, 0, obj_classscene_slash_Step_0_gml_60_0, obj_classscene_slash_Step_0_gml_61_0,
        obj_classscene_slash_Step_0_gml_62_0);
  /* con 10: the door can be read, Alphys talked to; the way out shut */
  thing(obj_readable_room1, 244, 51, 20, 20, 0);
  gone(ACT_ALPHYS);
  room_add_npc(obj_npc_facing, 50, 50);
  thing(obj_solidblock, 236, 52, 40, 20, ACT_DOOR2);
  d->flags |= OF_BACK;
  pl.spr = 0, pl.frozen = false;
  set_plot(2);
  L.con = 11;
  EV_END;
}

/* the Alphys obj_npc_facing becomes a marker again (and back) */
static void alphys_npc(bool npc) {
  for (int i = 0; i < MAX_OBJS; i++) {
    Obj *o = &objs[i];
    if (o->flags & OF_GONE || o->obj != obj_npc_facing || o->sprs[2] != spr_alphysu) continue;
    if (!npc) marker(spr_alphysr_shock, o->x / FX, o->y / FX, 0, ACT_ALPHYS);
    obj_free(o);
    break;
  }
  if (npc) {
    Obj *a = act(ACT_ALPHYS);
    int x = a->x / FX, y = a->y / FX;
    gone(ACT_ALPHYS);
    room_add_npc(obj_npc_facing, x, y);
  }
}

/* obj_classscene from con 20: Berdly, then Susie */
static int ev_class2(Ev *c) {
  Obj *a = act(ACT_ALPHYS), *d = act(ACT_DOOR), *su = act(ACT_SUSIE);
  EV_BEGIN;
  pl.frozen = true;
  WAIT(2);
  pl.dir = DIR_UP;
  TALKF(FC_BERDLY, 3, obj_classscene_slash_Step_0_gml_107_0, obj_classscene_slash_Step_0_gml_108_0,
        obj_classscene_slash_Step_0_gml_109_0, obj_classscene_slash_Step_0_gml_110_0,
        obj_classscene_slash_Step_0_gml_111_0, obj_classscene_slash_Step_0_gml_112_0);
  /* con 23: the door slams: Susie */
  g_shake = 5;
  d->spr = spr_classdoorslam, d->img = 0, d->ispd = FX / 2;
  d->flags = (uint16_t)((d->flags & ~OF_BACK) | OF_FRONT);
  marker(spr_susied_plain, 237, 24, 0, ACT_SUSIE);
  gone(ACT_DOOR2);
  WAIT(4);
  alphys_npc(false);
  WAIT(6);
  d->ispd = 0, d->flags = (uint16_t)((d->flags & ~OF_FRONT) | OF_BACK);
  WAIT(50);
  TALKF_NOWAIT(FC_ALPHYS, 2, obj_classscene_slash_Step_0_gml_190_0);
  WAIT(20);
  WAIT_UNTIL(!text_active());
  su->ispd = FX / 10, su->vs = FX / 2;
  WAIT(40);
  su->img = 0, su->ispd = 0, su->vs = 0;
  WAIT(30);
  TALKF(FC_SUSIE, 0, obj_classscene_slash_Step_0_gml_203_0, obj_classscene_slash_Step_0_gml_204_0,
        obj_classscene_slash_Step_0_gml_205_0, obj_classscene_slash_Step_0_gml_206_0,
        obj_classscene_slash_Step_0_gml_207_0, F_('S', 0), obj_classscene_slash_Step_0_gml_209_0,
        obj_classscene_slash_Step_0_gml_210_0);
  a->spr = spr_alphysd;
  WAIT(40);
  TALKF(FC_ALPHYS, 6, obj_classscene_slash_Step_0_gml_230_0, obj_classscene_slash_Step_0_gml_231_0);
  a->spr = spr_alphysr, a->hs = 3 * FX, a->ispd = FX / 5;
  WAIT(26);
  a->spr = spr_alphysu, a->img = 0, a->ispd = 0, a->hs = 0;
  WAIT(30);
  TALKF(FC_ALPHYS, 6, obj_classscene_slash_Step_0_gml_263_0);
  a->spr = spr_alphysl;
  WAIT(20);
  a->spr = spr_alphysr;
  WAIT(20);
  a->spr = spr_alphysd;
  WAIT(30);
  TALKF(FC_ALPHYS, 8, obj_classscene_slash_Step_0_gml_294_0, obj_classscene_slash_Step_0_gml_295_0,
        obj_classscene_slash_Step_0_gml_296_0, obj_classscene_slash_Step_0_gml_298_0,
        obj_classscene_slash_Step_0_gml_299_0, obj_classscene_slash_Step_0_gml_300_0,
        obj_classscene_slash_Step_0_gml_301_0, obj_classscene_slash_Step_0_gml_302_0,
        obj_classscene_slash_Step_0_gml_303_0);
  WAIT(90);
  TALKF(FC_ALPHYS, 6, obj_classscene_slash_Step_0_gml_319_0, obj_classscene_slash_Step_0_gml_320_0);
  a->spr = spr_alphysr;
  WAIT(90);
  a->spr = spr_alphysd;
  TALKF_NOWAIT(FC_ALPHYS, 9, obj_classscene_slash_Step_0_gml_336_0, obj_classscene_slash_Step_0_gml_337_0,
               obj_classscene_slash_Step_0_gml_338_0, obj_classscene_slash_Step_0_gml_339_0,
               obj_classscene_slash_Step_0_gml_340_0, obj_classscene_slash_Step_0_gml_341_0,
               obj_classscene_slash_Step_0_gml_342_0);
  WAIT_UNTIL(!text_active() || text_msgno() >= 4);
  a->spr = spr_alphysr;
  WAIT_UNTIL(!text_active());
  su->vs = -FX, su->spr = spr_susieu, su->ispd = FX / 5;
  WAIT(15);
  gone(ACT_SUSIE);
  g_shake = 5;
  d->img = 0;
  WAIT(50);
  a->spr = spr_alphysd;
  TALKF(FC_ALPHYS, 4, obj_classscene_slash_Step_0_gml_394_0, obj_classscene_slash_Step_0_gml_395_0,
        obj_classscene_slash_Step_0_gml_396_0);
  /* con 57: the way out */
  for (int i = 0; i < MAX_OBJS; i++)
    if (!(objs[i].flags & OF_GONE) && objs[i].obj == obj_readable_room1 && objs[i].inst < 0) obj_free(&objs[i]);
  thing(obj_doorB, 242, 51, 20, 20, 0);
  set_plot(3);
  pl.dir = DIR_DOWN;
  alphys_npc(true);
  pl.frozen = false;
  L.con = 58;
  EV_END;
}

/* obj_schoollobbycutscene (type 2), after class: Susie and the chalk */
static int ev_lobby_susie(Ev *c) {
  Obj *s = act(ACT_SUSIE), *k = act(ACT_K);
  EV_BEGIN;
  pl.frozen = true;
  WAIT(50);
  k->spr = spr_krisr;
  s->spr = spr_susie_eatchalk, s->img = 0, s->ispd = FX / 5;
  WAIT_UNTIL(s->img >= 21 * FX);
  s->spr = spr_susier, s->ispd = 0, s->img = 0;
  WAIT(40);
  s->spr = spr_susied;
  WAIT(30);
  s->spr = spr_susiel, s->hs = -FX / 2, s->ispd = FX / 10;
  WAIT(40);
  s->x = 220 * FX, s->hs = 0, s->img = 0, s->ispd = 0;
  marker(spr_exc, 230, 182, 0, ACT_EXC);
  WAIT(40);
  gone(ACT_EXC);
  WAIT(30);
  k->spr = spr_krisr;
  TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_193_0, obj_schoollobbycutscene_slash_Step_0_gml_194_0);
  s->spr = spr_susieu;
  WAIT(60);
  s->spr = spr_susier;
  TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_209_0, obj_schoollobbycutscene_slash_Step_0_gml_210_0);
  WAIT(90);
  s->spr = spr_susier_lookup;
  TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_225_0, obj_schoollobbycutscene_slash_Step_0_gml_226_0);
  WAIT(60);
  s->spr = spr_susied_plain;
  WAIT(30);
  s->spr = spr_susiel;
  WAIT(60);
  TALKF(FC_SUSIE, 1, obj_schoollobbycutscene_slash_Step_0_gml_254_0);
  s->hs = -FX, s->ispd = FX / 10;
  WAIT(56);
  k->ispd = FX / 10, k->hs = -FX / 2;
  WAIT(80);
  k->hs = 0, k->img = 0, k->ispd = 0;
  s->hs = 0, s->img = 0, s->ispd = 0;
  WAIT(50);
  TALKF(FC_SUSIE, 1, obj_schoollobbycutscene_slash_Step_0_gml_303_0);
  k->flags |= OF_HIDDEN;
  s->spr = spr_susie_krisshoulder, s->img = 0, s->ispd = FX / 5;
  WAIT(25);
  s->ispd = 0;
  WAIT(30);
  TALKF(FC_SUSIE, 1, obj_schoollobbycutscene_slash_Step_0_gml_330_0);
  WAIT(50);
  s->spr = spr_susie_krisgrab, s->img = 0, s->ispd = FX / 3;
  WAIT(15);
  s->ispd = 0;
  WAIT(60);
  TALKF(FC_SUSIE, 2, obj_schoollobbycutscene_slash_Step_0_gml_374_0);
  WAIT(60);
  TALKF(FC_SUSIE, 2, obj_schoollobbycutscene_slash_Step_0_gml_389_0, obj_schoollobbycutscene_slash_Step_0_gml_390_0,
        obj_schoollobbycutscene_slash_Step_0_gml_391_0, obj_schoollobbycutscene_slash_Step_0_gml_392_0,
        obj_schoollobbycutscene_slash_Step_0_gml_393_0, obj_schoollobbycutscene_slash_Step_0_gml_394_0,
        obj_schoollobbycutscene_slash_Step_0_gml_395_0, obj_schoollobbycutscene_slash_Step_0_gml_396_0,
        obj_schoollobbycutscene_slash_Step_0_gml_397_0, obj_schoollobbycutscene_slash_Step_0_gml_398_0,
        obj_schoollobbycutscene_slash_Step_0_gml_399_0, obj_schoollobbycutscene_slash_Step_0_gml_400_0,
        obj_schoollobbycutscene_slash_Step_0_gml_401_0, obj_schoollobbycutscene_slash_Step_0_gml_402_0);
  s->spr = spr_susie_grabsmile, s->img = 0, s->ispd = FX / 5;
  WAIT(20);
  s->ispd = 0;
  WAIT(30);
  say_noskip(FC_SUSIE, 3, obj_schoollobbycutscene_slash_Step_0_gml_432_0);
  WAIT_UNTIL(!text_active());
  s->img = 0, s->ispd = FX / 15, s->spr = spr_susie_krisgrab_eat;
  WAIT(89);
  s->ispd = 0;
  WAIT(60);
  s->spr = spr_susie_krisdrop, s->ispd = FX / 3, s->img = 0;
  WAIT(12);
  s->ispd = 0;
  WAIT(30);
  k->flags &= (uint16_t)~OF_HIDDEN, k->spr = spr_krisr_sit, k->x = s->x - 19 * FX;
  s->img = 0, s->spr = spr_susier;
  TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_499_0);
  s->hs = 2 * FX, s->ispd = FX / 5;
  WAIT(30);
  s->img = 0, s->ispd = 0, s->hs = 0;
  WAIT(30);
  s->spr = spr_susier_lookup;
  TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_532_0, obj_schoollobbycutscene_slash_Step_0_gml_533_0);
  s->spr = spr_susiel;
  WAIT(30);
  /* con 57: "How's that sound?" (msc 104), and after 30 frames the choice is made for Kris */
  TALKF_NOWAIT(FC_SUSIE, 0, scr_text_slash_scr_text_gml_79_0, scr_text_slash_scr_text_gml_80_0,
               scr_text_slash_scr_text_gml_81_0, scr_text_slash_scr_text_gml_82_0);
  WAIT_UNTIL(!text_active() || text_choosing());
  WAIT(30);
  text_choose(1);
  WAIT_UNTIL(!text_active());
  s->spr = spr_susier;
  TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_582_0, obj_schoollobbycutscene_slash_Step_0_gml_583_0,
        obj_schoollobbycutscene_slash_Step_0_gml_584_0);
  s->ispd = FX / 5, s->hs = 2 * FX;
  WAIT(20);
  s->hs = 0, s->ispd = 0, s->img = 0;
  WAIT(30);
  TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_616_0);
  /* con 64: Kris gets up; Susie leads the way (type 3) */
  thing(obj_readable_room1, 110, 200, 20, 20, 0);
  pl.x = k->x / FX + 6, pl.y = k->y / FX + 2, pl.dir = DIR_RIGHT;
  gone(ACT_K);
  pl.hidden = false, pl.frozen = false;
  L.type = 3, L.scon = 1, L.px = pl.x, L.py = pl.y;
  EV_END;
}

/* type 3: Susie runs ahead (as fast as Kris, when he runs) to the hall going north, and waits */
static int ev_lobby_hall(Ev *c) {
  Obj *s = act(ACT_SUSIE);
  EV_BEGIN;
  pl.frozen = true;
  if (L.ran < 15) {
    TALKF(FC_SUSIE, 1, obj_schoollobbycutscene_slash_Step_0_gml_719_0, obj_schoollobbycutscene_slash_Step_0_gml_720_0,
          obj_schoollobbycutscene_slash_Step_0_gml_721_0, obj_schoollobbycutscene_slash_Step_0_gml_722_0);
  } else {
    set_flag(200, 1);
    TALKF(FC_SUSIE, 1, obj_schoollobbycutscene_slash_Step_0_gml_727_0, obj_schoollobbycutscene_slash_Step_0_gml_728_0,
          obj_schoollobbycutscene_slash_Step_0_gml_729_0, obj_schoollobbycutscene_slash_Step_0_gml_730_0);
  }
  for (int i = 0; i < MAX_OBJS; i++)
    if (!(objs[i].flags & OF_GONE) && objs[i].obj == obj_doorC) obj_free(&objs[i]);
  s->vs = -FX, s->spr = spr_susieu, s->ispd = FX / 5;
  {
    /* Kris walks to (450, 20), a unit a frame */
    float dx = 450.f - (float)pl.x, dy = 20.f - (float)pl.y, d = sqrtf(dx * dx + dy * dy);
    pl.spr = spr_krisu;
    if (d > 0) pl_speed((int)(dx * FX / d), (int)(dy * FX / d), FX / 5);
  }
  fade_out(30);
  WAIT(35);
  set_plot(4);
  L.fade_sp = 0;
  world_enter_marker(room_schooldoor, 0);
  world_fade_in();
  EV_END;
}

/* Susie's guard words in the lobby: not that way */
static int ev_lobby_guard(Ev *c) {
  EV_BEGIN;
  pl.frozen = true;
  if (c->self == NULL && L.guard == 1) {
    pl.dir = DIR_LEFT;
    if (L.teast++ > 0) TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_784_0);
    else
      TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_776_0, obj_schoollobbycutscene_slash_Step_0_gml_777_0,
            obj_schoollobbycutscene_slash_Step_0_gml_778_0, obj_schoollobbycutscene_slash_Step_0_gml_779_0,
            obj_schoollobbycutscene_slash_Step_0_gml_780_0);
  } else {
    pl.dir = DIR_UP;
    if (L.tsouth++ > 0) TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_805_0);
    else
      TALKF(FC_SUSIE, 0, obj_schoollobbycutscene_slash_Step_0_gml_799_0, obj_schoollobbycutscene_slash_Step_0_gml_800_0,
            obj_schoollobbycutscene_slash_Step_0_gml_801_0);
  }
  pl.frozen = false;
  EV_END;
}

/* obj_darkdoor: the closet door, and the dark behind it */
static int ev_darkdoor(Ev *c) {
  Obj *s = act(ACT_SUSIE), *k = act(ACT_K), *d = act(ACT_DOOR);
  EV_BEGIN;
  pl.frozen = true;
  WAIT(90);
  s->vs = 0, s->img = 0, s->ispd = 0;
  k->vs = 0, k->img = 0, k->ispd = 0;
  WAIT(30);
  TALKF(FC_SUSIE, 0, obj_darkdoor_slash_Step_0_gml_21_0, obj_darkdoor_slash_Step_0_gml_22_0);
  d->img = FX;
  WAIT(60);
  L.open = 1;
  WAIT(60);
  s->vs = FX / 2, s->ispd = FX / 10;
  k->vs = FX / 2, k->ispd = FX / 10;
  WAIT(30);
  s->vs = 0, s->img = 0, s->ispd = 0;
  k->vs = 0, k->img = 0, k->ispd = 0;
  WAIT(30);
  s->spr = spr_susiel;
  TALKF(FC_SUSIE, 5, obj_darkdoor_slash_Step_0_gml_72_0, obj_darkdoor_slash_Step_0_gml_73_0,
        obj_darkdoor_slash_Step_0_gml_74_0);
  s->spr = spr_susieu;
  WAIT(90);
  s->spr = spr_susiel;
  TALKF(FC_SUSIE, 5, obj_darkdoor_slash_Step_0_gml_90_0);
  k->vs = FX / 2, k->ispd = FX / 10;
  WAIT(30);
  k->vs = 0, k->img = 0, k->ispd = 0;
  WAIT(60);
  s->spr = spr_susiel;
  TALKF(FC_SUSIE, 5, obj_darkdoor_slash_Step_0_gml_117_0);
  s->spr = spr_susieu;
  WAIT(90);
  s->spr = spr_susiel;
  TALKF(FC_SUSIE, 5, obj_darkdoor_slash_Step_0_gml_132_0);
  s->spr = spr_susieu, s->vs = -FX / 2, s->ispd = FX / 10;
  k->vs = -FX / 2, k->ispd = FX / 10;
  WAIT(30);
  fade_out(30);
  WAIT(35);
  set_plot(5);
  L.fade_sp = 0;
  world_enter_marker(room_insidecloset, 0);
  world_fade_in();
  EV_END;
}

/* obj_insideclosetcutscene: Susie leads into the dark, a stop at a time, then the floor gives */
static int ev_closet(Ev *c) {
  Obj *s = act(ACT_SUSIE);
  EV_BEGIN;
  pl.frozen = true;
  switch (L.con) {
    case 0:
      WAIT(30);
      TALKF(FC_SUSIE, 0, obj_insideclosetcutscene_slash_Step_0_gml_62_0, obj_insideclosetcutscene_slash_Step_0_gml_63_0,
            obj_insideclosetcutscene_slash_Step_0_gml_64_0);
      break;
    case 3:
      s->spr = spr_susiel;
      TALKF(FC_SUSIE, 0, obj_insideclosetcutscene_slash_Step_0_gml_97_0, obj_insideclosetcutscene_slash_Step_0_gml_98_0);
      break;
    case 6:
      s->spr = spr_susiel;
      TALKF(FC_SUSIE, 0, obj_insideclosetcutscene_slash_Step_0_gml_134_0, obj_insideclosetcutscene_slash_Step_0_gml_135_0,
            obj_insideclosetcutscene_slash_Step_0_gml_136_0);
      break;
    default: break;
  }
  if (L.con < 9) {
    /* she walks on (as fast as Kris, when he runs) */
    s->spr = spr_susier, s->ispd = FX / 5, s->hs = 3 * FX;
    L.con++;
    pl.frozen = false;
    return 1;
  }
  s->spr = spr_susiel;
  TALKF(FC_SUSIE, 0, obj_insideclosetcutscene_slash_Step_0_gml_180_0, obj_insideclosetcutscene_slash_Step_0_gml_181_0,
        obj_insideclosetcutscene_slash_Step_0_gml_182_0, obj_insideclosetcutscene_slash_Step_0_gml_183_0,
        obj_insideclosetcutscene_slash_Step_0_gml_184_0, obj_insideclosetcutscene_slash_Step_0_gml_185_0,
        obj_insideclosetcutscene_slash_Step_0_gml_186_0, obj_insideclosetcutscene_slash_Step_0_gml_187_0);
  /* con 15: back to the left, a long way */
  pl.x -= 140, pl.spr = spr_krisl, pl.img = 0;
  pl_speed(-3 * FX, 0, FX / 5);
  s->x -= 140 * FX, s->hs = -3 * FX, s->spr = spr_susiel, s->ispd = FX / 5;
  WAIT(121);
  s->spr = spr_susiel_plain, s->img = 0, s->ispd = 0, s->hs = 0;
  pl_halt();
  g_tiles_hidden = true;
  L.papegrey = 1;
  WAIT(60);
  TALKF(FC_SUSIE, 0, obj_insideclosetcutscene_slash_Step_0_gml_237_0);
  s->hs = -5 * FX, s->ispd = FX / 2;
  WAIT(20);
  s->img = 0, s->ispd = 0, s->hs = 0;
  TALKF(FC_SUSIE, 9, obj_insideclosetcutscene_slash_Step_0_gml_266_0, obj_insideclosetcutscene_slash_Step_0_gml_267_0);
  L.papeshake = 1;
  WAIT(30);
  TALKF(FC_SUSIE, 0, obj_insideclosetcutscene_slash_Step_0_gml_284_0);
  s->ispd = FX / 5, s->hs = FX;
  WAIT(31);
  s->img = 0, s->ispd = 0, s->hs = 0;
  WAIT(30);
  TALKF(FC_SUSIE, 0, obj_insideclosetcutscene_slash_Step_0_gml_313_0);
  /* con 62: the papers fly, the two of them edge on */
  L.papeshake = 0, L.papefall = 1;
  pl_speed(FX * 4 / 5, 0, FX / 10);
  s->hs = FX * 4 / 5, s->ispd = FX / 10;
  WAIT(81);
  /* con 70: they fall */
  s->hs = 0;
  cam_locked = true;
  pl.hidden = true;
  {
    Obj *k = marker(spr_kris_fall, pl.x, pl.y, 0, ACT_K);
    k->vs = FX;
  }
  s->img = 0, s->ispd = 0, s->vs = FX, s->spr = spr_susie_fall;
  L.grav = 1;
  WAIT(51);
  L.rate = 5.f, L.rate_alpha = 1.8f, L.bgdraw = 1;
  WAIT(150 + 1 + 80 + 1 + 260 + 2);
  set_plot(10);
  pl_halt();
  pl.spr = 0;
  world_enter_marker(room_dark1, 0);
  EV_END;
}

/* Temmie in class (obj_tem_school): an egg, once */
static int ev_tem(Ev *c) {
  Obj *t = c->self;
  EV_BEGIN;
  {
    bool left = pl.dir == DIR_LEFT;
    int ids[3] = {obj_tem_school_slash_Other_10_gml_8_0, -1, -1};
    if (L.egcon == 0 && plot() < 3) L.egcon = 1;
    if (L.tem_talked >= 1) ids[0] = obj_tem_school_slash_Other_10_gml_13_0;
    if (L.tem_talked >= 1 && left)
      ids[0] = obj_tem_school_slash_Other_10_gml_20_0, ids[1] = obj_tem_school_slash_Other_10_gml_21_0;
    if (plot() == 3) {
      if (L.egcon == 0) ids[0] = obj_tem_school_slash_Other_10_gml_29_0, ids[1] = obj_tem_school_slash_Other_10_gml_30_0;
      if (L.egcon == 3) {
        ids[0] = obj_tem_school_slash_Other_10_gml_34_0, ids[1] = -1;
        if (left) ids[0] = obj_tem_school_slash_Other_10_gml_41_0;
      }
    }
    if (!left) t->spr = t->sprs[t->dir];
    L.tem_talked++;
    say_list(0, 0, ids);
  }
  t->ispd = FX / 5;
  WAIT_UNTIL(!text_active());
  t->ispd = 0, t->img = 0;
  if (L.egcon == 1) {
    L.egcon = 2;
    pl.frozen = true;
    for (c->v[0] = 1; c->v[0] <= 60; c->v[0]++) {
      t->spr = spr_tem_eggput, t->img = c->v[0] * FX / 10;
      WAIT(1);
    }
    t->spr = spr_tem_sit, t->img = 0;
    marker(spr_egg, t->x / FX + 29, t->y / FX + 3, 0, ACT_PROP2)->depth_bias = (int8_t)(spr_h(spr_tem_sit) - spr_h(spr_egg) - 3);
    L.egcon = 3;
    pl.frozen = false;
  }
  t->dir = 0, t->spr = t->sprs[0];
  EV_END;
}

int lw_event(Ev *c) {
  switch (c->id) {
    case EV_KRISROOM: return ev_krisroom(c);
    case EV_CAR: return ev_car(c);
    case EV_LOBBY_TORIEL: return ev_lobby_toriel(c);
    case EV_CLASS: return ev_class(c);
    case EV_LOBBY_SUSIE: return ev_lobby_susie(c);
    case EV_DARKDOOR: return ev_darkdoor(c);
    case EV_CLOSET: return ev_closet(c);
    case EV_CLASS2: return ev_class2(c);
    case EV_LOBBY_HALL: return ev_lobby_hall(c);
    case EV_LOBBY_GUARD: return ev_lobby_guard(c);
    case EV_TEM: return ev_tem(c);
    default: return 1;
  }
}
