/* G-Switch 2: Exact Story Ending Dialog Sequences (PlayState.js L565-L594, L1838-L1903) */
#include "gs_story.h"
#include "../../common/np_text.h"

typedef struct {
    bool        is_left;
    const char *text;
    float       duration;
} GsDialogLine;

static const GsDialogLine s_level1_dialogs[] = {
    { true,  T("Where... where am I?\n... WHO am I?\n\nI can't remember anything..."), 9.0f },
    { false, T("Ah, I see you are regaining\nconsciousness."), 5.0f },
    { true,  T("? ? ? ? ? ?\nWhat voice is this?\nWho are you?!"), 5.0f },
    { false, T("There's no time to explain now.\n\nLook out ahead!"), 5.0f },
    { true,  T("\n. . ."), 3.0f }
};

static const GsDialogLine s_level2_dialogs[] = {
    { true,  T("Wow, that was amazing!!!\n\nHow did I get such reflexes?\nI didn't miss a single jump!"), 8.5f },
    { false, T("\nWell actually, you did\nmiss a FEW."), 4.8f },
    { true,  T("\nWhat do you mean?\nMy run was flawless!"), 5.5f },
    { false, T("No, you died. Lots of times.\n\nWe just made a new clone\nof your mind each time."), 6.5f },
    { true,  T("... I died?\n... A new clone?\n\nWhy?"), 5.0f },
    { false, T("Would you rather remember\neach of your incredibly\nagonizing deaths?"), 6.7f },
    { true,  T("\nI... guess... not..."), 3.6f },
    { false, T("I thought so.\n\nLook sharp now.\nYour ultimate test is next!"), 6.7f }
};

static const GsDialogLine s_level3_dialogs[] = {
    { false, T("Excellent!\n\nYou have performed much better\nthan expected."), 5.6f },
    { true,  T("\nGreat. Now can you tell me\nwhat is going on?!"), 4.4f },
    { false, T("Of course.\n\nIt is quite simple, actually."), 3.7f },
    { false, T("We are in the process of\ncreating the ultimate mind.\nYou volunteered to become\npart of the experiment."), 8.3f },
    { false, T("Humankind is on the brink of\nextinction, and you are\nour last hope."), 6.0f },
    { true,  T("\nReally..."), 2.5f },
    { false, T("You are now inside a\nsimulation. We are using it\nto run multiple tests\non your mind."), 6.8f },
    { false, T("When you fail a test, we\nreplace your mind with a\nslightly different version,\nand try again."), 7.3f },
    { false, T("In other words, we are using\nyou to artificially accelerate\nthe process of evolution."), 6.0f },
    { true,  T("\nWell that's... depressing."), 3.5f },
    { false, T("Hopefully, your then superior\nmind will give us a solution\nto our predicament."), 6.4f },
    { true,  T("How do I know if you're\ntelling me the truth?\nFor all I know you're the\none causing the trouble."), 6.4f },
    { false, T("Haha, well, I guess you can't\nknow for sure.\nYou'll have to trust your\ninstinct."), 5.8f },
    { true,  T("\nI'm just a rat in\na maze..."), 4.0f },
    { false, T("Not so much anymore.\nNow that this test is done,\nyou are free to do\nas you wish."), 6.1f },
    { false, T("You may try playing endless\nmode, or multiplayer with\nfriends! It's a lot of fun!"), 6.3f },
    { true,  T("\n... What are you\ntalking about?"), 4.0f },
    { false, T("You can even stop playing,\nif you wish!\n\nYou are now free."), 5.0f },
    { true,  T("\n! ! ! ! ! ! ! !"), 2.8f },
    { false, T("The experiment will continue\nanother day, once you are ready.\n\nUntil we meet again, my friend."), 10.5f }
};

void gs_story_reset(GsGame *g) {
    GsDialogState *d = &g->dialog;
    d->active = false;
    d->loaded = false;
    d->is_left = true;
    d->phase = 0;
    d->step = 0;
    d->timer = 0.0f;
    d->last_time = 0.0f;
    d->duration = 3.0f;
    d->plate_y = GS_VIEW_H + 10.0f;
    d->plate_vy = 0.0f;
    d->plate_alpha = 0.0f;
    d->char_x = -20.0f;
    d->char_vx = 0.0f;
    d->char_alpha = 0.0f;
    d->text_visible = false;
    d->text_alpha = 0.0f;
    d->text = "";
}

static void show_dialog(GsDialogState *d, const GsDialogLine *line) {
    d->active = true;
    d->loaded = true;
    d->is_left = line->is_left;
    d->text = line->text;
    d->duration = line->duration;
    d->plate_y = GS_VIEW_H + 10.0f;
    d->plate_vy = -800.0f;
    d->plate_alpha = 0.0f;
    d->char_alpha = 0.05f;
    if (d->is_left) {
        d->char_x = -20.0f;
        d->char_vx = 50.0f;
    } else {
        d->char_x = GS_VIEW_W - 130.0f;
        d->char_vx = -50.0f;
    }
    d->text_visible = false;
    d->text_alpha = 0.0f;
    d->timer = 0.0f;
    d->last_time = 0.0f;
    d->step = 1;
}

static void update_dialog(GsGame *g, float dt) {
    GsDialogState *d = &g->dialog;
    d->timer += dt;

    /* Allow skipping dialog line with any action key after 4.75s (PlayState.js L1850) */
    uint64_t skip_mask = g->keys_pressed & ~(gs_key_bit(GS_KEY_BACK) | gs_key_bit(GS_KEY_HOME) | gs_key_bit(GS_KEY_ON_OFF));
    if (g->processing_ending > 4.75f && skip_mask != 0u) {
        if (d->step < 4) {
            d->text_visible = false;
            d->step = 4;
        }
        d->timer = 99999.0f;
        d->last_time = 0.0f;
    }

    /* Integrate plate & portrait slide */
    d->plate_y += d->plate_vy * dt;
    d->char_x  += d->char_vx * dt;

    if ((d->step >= 3 && d->timer > d->last_time + d->duration + 0.05f) || d->timer > 9999.0f) {
        d->char_alpha -= 5.0f * dt;
        if (d->char_alpha < 0.0f) d->char_alpha = 0.0f;
        d->char_vx = d->is_left ? -30.0f : 30.0f;
    } else if (d->step < 3) {
        if (d->is_left && d->char_x > 0.0f) {
            d->char_x = 0.0f;
            d->char_vx = 0.0f;
        } else if (!d->is_left && d->char_x < GS_VIEW_W - 150.0f) {
            d->char_x = GS_VIEW_W - 150.0f;
            d->char_vx = 0.0f;
        }
        d->char_alpha += 3.0f * dt;
        if (d->char_alpha > 1.0f) d->char_alpha = 1.0f;
    }

    if (d->step == 1) {
        d->plate_alpha += 3.0f * dt;
        if (d->plate_alpha > 1.0f) d->plate_alpha = 1.0f;
        if (d->plate_y <= 276.0f) {
            d->plate_y = 276.0f;
            d->plate_vy = 0.0f;
            d->plate_alpha = 1.0f;
            d->last_time = d->timer;
            d->step++;
        }
    } else if (d->step == 2 && d->timer > d->last_time + 0.37f) {
        d->text_visible = true;
        d->text_alpha = 1.0f;
        d->step++;
    } else if (d->step == 3 && d->timer > d->last_time + d->duration) {
        d->text_alpha -= 4.0f * dt;
        if (d->text_alpha <= 0.0f) {
            d->text_alpha = 0.0f;
            d->last_time = d->timer;
            d->step++;
        }
    } else if (d->step == 4 && d->timer > d->last_time + 0.12f) {
        d->plate_vy = 800.0f;
        d->last_time = d->timer;
        d->step++;
    } else if (d->step == 5) {
        d->plate_alpha -= 3.0f * dt;
        if (d->plate_alpha < 0.0f) d->plate_alpha = 0.0f;
        if (d->plate_y > GS_VIEW_H + 10.0f) {
            d->plate_alpha = 0.0f;
            d->plate_vy = 0.0f;
            d->last_time = d->timer;
            d->active = false;
            d->step++;
        }
    }
}

void gs_story_update(GsGame *g, float elapsed) {
    if (g->processing_ending <= 0.0f) return;

    const GsDialogLine *lines = s_level1_dialogs;
    int count = (int)(sizeof(s_level1_dialogs) / sizeof(s_level1_dialogs[0]));
    if (g->save.level == 2) {
        lines = s_level2_dialogs;
        count = (int)(sizeof(s_level2_dialogs) / sizeof(s_level2_dialogs[0]));
    } else if (g->save.level == 3) {
        lines = s_level3_dialogs;
        count = (int)(sizeof(s_level3_dialogs) / sizeof(s_level3_dialogs[0]));
    }

    GsDialogState *d = &g->dialog;
    if (d->phase < count * 2) {
        if ((d->phase & 1) == 0) {
            if (d->phase == 0 && g->processing_ending <= 3.8f) {
                /* Wait 3.8s before first dialog (PlayState.START_DIALOG_TIME) */
            } else {
                show_dialog(d, &lines[d->phase >> 1]);
                d->phase++;
            }
        } else {
            update_dialog(g, elapsed);
            if (d->step == 6) {
                d->phase++;
                if (d->phase == count * 2) {
                    g->change_zone_time = g->processing_ending + 1.6f;
                }
            }
        }
    }

    if (g->processing_ending > g->change_zone_time && !g->cam.fade_active) {
        g->cam.fade_color = 0x0000u;
        g->cam.fade_alpha = 0.0f;
        g->cam.fade_duration = (g->save.level == 3) ? 3.6f : 1.5f;
        g->cam.fade_in = false;
        g->cam.fade_active = true;
        g->cam.fade_cb = 2; /* ending next level / menu */
    }

    g->processing_ending += elapsed;
}
