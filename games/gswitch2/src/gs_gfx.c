/* G-Switch 2: 320x240 RGB565 Banded Software Renderer Implementation */
#include "gs_gfx.h"
#include <math.h>
#include <string.h>
#include "../../common/np_text.h"

/* Static 15,360-byte band framebuffer + 1,024-byte player frame decode scratch */
static uint16_t s_band_buf[GS_SCREEN_W * GS_BAND_H];
static uint8_t  s_player_scratch[GS_PLAYER_PX * GS_PLAYER_PX];
static int16_t  s_cached_char = -1;
static int16_t  s_cached_frame = -1;

static inline uint16_t blend565(uint16_t dst, uint16_t src, uint8_t a32) {
    if (a32 >= 32u) return src;
    if (a32 == 0u)  return dst;
    uint32_t d = ((uint32_t)dst | ((uint32_t)dst << 16)) & 0x07E0F81Fu;
    uint32_t s = ((uint32_t)src | ((uint32_t)src << 16)) & 0x07E0F81Fu;
    uint32_t res = ((s * a32 + d * (32u - a32)) >> 5) & 0x07E0F81Fu;
    return (uint16_t)(res | (res >> 16));
}

void gs_gfx_begin_band(GsBand *band, int y0) {
    band->y0 = y0;
    band->y1 = y0 + GS_BAND_H;
    if (band->y1 > GS_SCREEN_H) band->y1 = GS_SCREEN_H;
    band->pixels = s_band_buf;
}

void gs_gfx_end_band(const GsBand *band) {
    gs_plat_push_rect(0, band->y0, GS_SCREEN_W, band->y1 - band->y0, band->pixels);
}

void gs_gfx_clear(const GsBand *b, uint16_t color) {
    int count = GS_SCREEN_W * (b->y1 - b->y0);
    uint16_t *p = b->pixels;
    for (int i = 0; i < count; i++) {
        p[i] = color;
    }
}

void gs_gfx_fill_rect(const GsBand *b, int x, int y, int w, int h, uint16_t color) {
    int x0 = x < 0 ? 0 : x;
    int x1 = (x + w) > GS_SCREEN_W ? GS_SCREEN_W : (x + w);
    int y0 = y < b->y0 ? b->y0 : y;
    int y1 = (y + h) > b->y1 ? b->y1 : (y + h);
    if (x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *row = b->pixels + (yy - b->y0) * GS_SCREEN_W;
        for (int xx = x0; xx < x1; xx++) {
            row[xx] = color;
        }
    }
}

void gs_gfx_fill_rect_alpha(const GsBand *b, int x, int y, int w, int h, uint16_t color, uint8_t alpha32) {
    if (alpha32 == 0u) return;
    if (alpha32 >= 32u) {
        gs_gfx_fill_rect(b, x, y, w, h, color);
        return;
    }
    int x0 = x < 0 ? 0 : x;
    int x1 = (x + w) > GS_SCREEN_W ? GS_SCREEN_W : (x + w);
    int y0 = y < b->y0 ? b->y0 : y;
    int y1 = (y + h) > b->y1 ? b->y1 : (y + h);
    if (x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *row = b->pixels + (yy - b->y0) * GS_SCREEN_W;
        for (int xx = x0; xx < x1; xx++) {
            row[xx] = blend565(row[xx], color, alpha32);
        }
    }
}

void gs_gfx_draw_rect_outline(const GsBand *b, int x, int y, int w, int h, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    gs_gfx_fill_rect(b, x, y, w, 1, color);
    gs_gfx_fill_rect(b, x, y + h - 1, w, 1, color);
    gs_gfx_fill_rect(b, x, y, 1, h, color);
    gs_gfx_fill_rect(b, x + w - 1, y, 1, h, color);
}

void gs_gfx_fill_slanted_rect(const GsBand *b, int x, int y, int w, int h, int slant_left, int slant_right,
                              uint16_t fill_col, uint16_t border_col, uint8_t alpha32) {
    if (w <= 0 || h <= 0 || alpha32 == 0u) return;
    int y0 = y < b->y0 ? b->y0 : y;
    int y1 = (y + h) > b->y1 ? b->y1 : (y + h);
    if (y0 >= y1) return;

    for (int yy = y0; yy < y1; yy++) {
        int dy = yy - y;
        int lx = x + (slant_left * dy) / h;
        int rx = x + w + (slant_right * dy) / h;
        if (lx >= rx) continue;
        int cx0 = lx < 0 ? 0 : lx;
        int cx1 = rx > GS_SCREEN_W ? GS_SCREEN_W : rx;
        if (cx0 >= cx1) continue;

        uint16_t *row = b->pixels + (yy - b->y0) * GS_SCREEN_W;
        bool is_top_bot = (dy == 0 || dy == h - 1);
        for (int xx = cx0; xx < cx1; xx++) {
            bool is_edge = is_top_bot || xx == lx || xx == rx - 1;
            uint16_t c = is_edge ? border_col : fill_col;
            row[xx] = (alpha32 >= 32u) ? c : blend565(row[xx], c, alpha32);
        }
    }
}

void gs_gfx_apply_tint(const GsBand *b, uint16_t color, uint8_t alpha32) {
    if (alpha32 == 0u) return;
    if (alpha32 >= 32u) {
        gs_gfx_clear(b, color);
        return;
    }
    int count = GS_SCREEN_W * (b->y1 - b->y0);
    uint16_t *p = b->pixels;
    for (int i = 0; i < count; i++) {
        p[i] = blend565(p[i], color, alpha32);
    }
}

/* -------------------------------------------------------------------------
 * Row-Indexed RLE Blitters (Direct from Flash)
 * ------------------------------------------------------------------------- */
void gs_gfx_draw_rle(const GsBand *b, const GsRleSprite *spr, int dst_x, int dst_y) {
    int sw = (int)spr->w;
    int sh = (int)spr->h;
    if (dst_x >= GS_SCREEN_W || dst_x + sw <= 0) return;
    int sy0 = b->y0 - dst_y;
    if (sy0 < 0) sy0 = 0;
    int sy1 = b->y1 - dst_y;
    if (sy1 > sh) sy1 = sh;
    if (sy0 >= sy1) return;

    const uint16_t *pal = spr->pal;
    const uint8_t  *rle = spr->rle;
    const uint16_t *offs = spr->row_offs;

    for (int sy = sy0; sy < sy1; sy++) {
        uint16_t *dst_row = b->pixels + (dst_y + sy - b->y0) * GS_SCREEN_W;
        const uint8_t *p = rle + offs[sy];
        int sx = 0;
        while (sx < sw) {
            uint8_t cmd = *p++;
            if (cmd < 0x80u) {
                sx += (int)cmd + 1;
            } else if (cmd < 0xC0u) {
                int cnt = (int)(cmd & 0x3Fu) + 1;
                uint16_t col = pal[*p++];
                int dx0 = dst_x + sx;
                int dx1 = dx0 + cnt;
                if (dx0 < 0) dx0 = 0;
                if (dx1 > GS_SCREEN_W) dx1 = GS_SCREEN_W;
                for (int dx = dx0; dx < dx1; dx++) {
                    dst_row[dx] = col;
                }
                sx += cnt;
            } else {
                int cnt = (int)(cmd & 0x3Fu) + 1;
                int dx0 = dst_x + sx;
                int skip = 0;
                if (dx0 < 0) {
                    skip = -dx0;
                    dx0 = 0;
                }
                int take = cnt - skip;
                if (dx0 + take > GS_SCREEN_W) take = GS_SCREEN_W - dx0;
                const uint8_t *lit = p + skip;
                for (int i = 0; i < take; i++) {
                    dst_row[dx0 + i] = pal[lit[i]];
                }
                p += cnt;
                sx += cnt;
            }
        }
    }
}

void gs_gfx_draw_alpha_rle(const GsBand *b, const GsAlphaRleSprite *spr, int dst_x, int dst_y, uint8_t mul_alpha32) {
    if (mul_alpha32 == 0u) return;
    int sw = (int)spr->w;
    int sh = (int)spr->h;
    if (dst_x >= GS_SCREEN_W || dst_x + sw <= 0) return;
    int sy0 = b->y0 - dst_y;
    if (sy0 < 0) sy0 = 0;
    int sy1 = b->y1 - dst_y;
    if (sy1 > sh) sy1 = sh;
    if (sy0 >= sy1) return;

    const uint16_t *pal = spr->pal;
    const uint8_t  *a32_tbl = spr->alpha32;
    const uint8_t  *rle = spr->rle;
    const uint16_t *offs = spr->row_offs;
    bool full_mul = (mul_alpha32 >= 32u);

    for (int sy = sy0; sy < sy1; sy++) {
        uint16_t *dst_row = b->pixels + (dst_y + sy - b->y0) * GS_SCREEN_W;
        const uint8_t *p = rle + offs[sy];
        int sx = 0;
        while (sx < sw) {
            uint8_t cmd = *p++;
            if (cmd < 0x80u) {
                sx += (int)cmd + 1;
            } else if (cmd < 0xC0u) {
                int cnt = (int)(cmd & 0x3Fu) + 1;
                uint8_t idx = *p++;
                uint16_t col = pal[idx];
                uint8_t a = a32_tbl[idx];
                if (!full_mul) a = (uint8_t)(((unsigned)a * (unsigned)mul_alpha32 + 16u) >> 5);
                if (a > 0u) {
                    int dx0 = dst_x + sx;
                    int dx1 = dx0 + cnt;
                    if (dx0 < 0) dx0 = 0;
                    if (dx1 > GS_SCREEN_W) dx1 = GS_SCREEN_W;
                    if (a >= 32u) {
                        for (int dx = dx0; dx < dx1; dx++) dst_row[dx] = col;
                    } else {
                        for (int dx = dx0; dx < dx1; dx++) dst_row[dx] = blend565(dst_row[dx], col, a);
                    }
                }
                sx += cnt;
            } else {
                int cnt = (int)(cmd & 0x3Fu) + 1;
                int dx0 = dst_x + sx;
                int skip = 0;
                if (dx0 < 0) {
                    skip = -dx0;
                    dx0 = 0;
                }
                int take = cnt - skip;
                if (dx0 + take > GS_SCREEN_W) take = GS_SCREEN_W - dx0;
                const uint8_t *lit = p + skip;
                for (int i = 0; i < take; i++) {
                    uint8_t idx = lit[i];
                    uint8_t a = a32_tbl[idx];
                    if (!full_mul) a = (uint8_t)(((unsigned)a * (unsigned)mul_alpha32 + 16u) >> 5);
                    if (a >= 32u) {
                        dst_row[dx0 + i] = pal[idx];
                    } else if (a > 0u) {
                        dst_row[dx0 + i] = blend565(dst_row[dx0 + i], pal[idx], a);
                    }
                }
                p += cnt;
                sx += cnt;
            }
        }
    }
}

void gs_gfx_draw_rle_rot(const GsBand *b, const GsRleSprite *spr, int dst_x, int dst_y, uint16_t angle_deg) {
    if (angle_deg == 0u) {
        gs_gfx_draw_rle(b, spr, dst_x, dst_y);
        return;
    }
    int sz = (int)spr->w; /* Curved tracks are square (w == h) */
    if (dst_x >= GS_SCREEN_W || dst_x + sz <= 0 || dst_y >= b->y1 || dst_y + sz <= b->y0) return;

    const uint16_t *pal = spr->pal;
    const uint8_t  *rle = spr->rle;
    const uint16_t *offs = spr->row_offs;

    if (angle_deg == 180u) {
        /* (dx, dy) = (sz - 1 - sx, sz - 1 - sy) */
        int dy0 = dst_y < b->y0 ? b->y0 : dst_y;
        int dy1 = (dst_y + sz) > b->y1 ? b->y1 : (dst_y + sz);
        for (int dy = dy0; dy < dy1; dy++) {
            int sy = sz - 1 - (dy - dst_y);
            uint16_t *dst_row = b->pixels + (dy - b->y0) * GS_SCREEN_W;
            const uint8_t *p = rle + offs[sy];
            int sx = 0;
            while (sx < sz) {
                uint8_t cmd = *p++;
                if (cmd < 0x80u) {
                    sx += (int)cmd + 1;
                } else if (cmd < 0xC0u) {
                    int cnt = (int)(cmd & 0x3Fu) + 1;
                    uint16_t col = pal[*p++];
                    /* dx spans [dst_x + sz - sx - cnt .. dst_x + sz - 1 - sx] */
                    int rx0 = dst_x + sz - sx - cnt;
                    int rx1 = dst_x + sz - sx;
                    if (rx0 < 0) rx0 = 0;
                    if (rx1 > GS_SCREEN_W) rx1 = GS_SCREEN_W;
                    for (int dx = rx0; dx < rx1; dx++) dst_row[dx] = col;
                    sx += cnt;
                } else {
                    int cnt = (int)(cmd & 0x3Fu) + 1;
                    for (int i = 0; i < cnt; i++) {
                        int dx = dst_x + sz - 1 - (sx + i);
                        if ((unsigned)dx < (unsigned)GS_SCREEN_W) {
                            dst_row[dx] = pal[p[i]];
                        }
                    }
                    p += cnt;
                    sx += cnt;
                }
            }
        }
        return;
    }

    /* 90 deg CW:  (dx, dy) = (sz - 1 - sy, sx)
     * 270 deg CW: (dx, dy) = (sy, sz - 1 - sx) */
    int sx_clip_lo, sx_clip_hi;
    if (angle_deg == 90u) {
        sx_clip_lo = b->y0 - dst_y;
        sx_clip_hi = b->y1 - dst_y;
    } else {
        sx_clip_lo = sz - (b->y1 - dst_y);
        sx_clip_hi = sz - (b->y0 - dst_y);
    }
    if (sx_clip_lo < 0) sx_clip_lo = 0;
    if (sx_clip_hi > sz) sx_clip_hi = sz;
    if (sx_clip_lo >= sx_clip_hi) return;

    for (int sy = 0; sy < sz; sy++) {
        int dx = (angle_deg == 90u) ? (dst_x + sz - 1 - sy) : (dst_x + sy);
        if ((unsigned)dx >= (unsigned)GS_SCREEN_W) continue;

        const uint8_t *p = rle + offs[sy];
        int sx = 0;
        while (sx < sx_clip_hi) {
            uint8_t cmd = *p++;
            if (cmd < 0x80u) {
                sx += (int)cmd + 1;
            } else if (cmd < 0xC0u) {
                int cnt = (int)(cmd & 0x3Fu) + 1;
                uint16_t col = pal[*p++];
                int s0 = sx < sx_clip_lo ? sx_clip_lo : sx;
                int s1 = (sx + cnt) > sx_clip_hi ? sx_clip_hi : (sx + cnt);
                for (int s = s0; s < s1; s++) {
                    int dy = (angle_deg == 90u) ? (dst_y + s) : (dst_y + sz - 1 - s);
                    b->pixels[(dy - b->y0) * GS_SCREEN_W + dx] = col;
                }
                sx += cnt;
            } else {
                int cnt = (int)(cmd & 0x3Fu) + 1;
                int s0 = sx < sx_clip_lo ? sx_clip_lo : sx;
                int s1 = (sx + cnt) > sx_clip_hi ? sx_clip_hi : (sx + cnt);
                for (int s = s0; s < s1; s++) {
                    int dy = (angle_deg == 90u) ? (dst_y + s) : (dst_y + sz - 1 - s);
                    b->pixels[(dy - b->y0) * GS_SCREEN_W + dx] = pal[p[s - sx]];
                }
                p += cnt;
                sx += cnt;
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * 18x18 Tile Blitter with Exact 0/90/180/270 Rotation
 * ------------------------------------------------------------------------- */
void gs_gfx_draw_tile_18(const GsBand *b, int frame_idx, int dst_x, int dst_y, uint16_t angle_deg, uint8_t alpha32) {
    if (alpha32 == 0u) return;
    if (dst_x >= GS_SCREEN_W || dst_x + GS_TILE_PX <= 0) return;
    int dy0 = dst_y < b->y0 ? b->y0 : dst_y;
    int dy1 = (dst_y + GS_TILE_PX) > b->y1 ? b->y1 : (dst_y + GS_TILE_PX);
    if (dy0 >= dy1) return;

    int dx0 = dst_x < 0 ? 0 : dst_x;
    int dx1 = (dst_x + GS_TILE_PX) > GS_SCREEN_W ? GS_SCREEN_W : (dst_x + GS_TILE_PX);
    if (dx0 >= dx1) return;

    const uint8_t *src = gs_tile_frames_data + frame_idx * (GS_TILE_PX * GS_TILE_PX);
    const uint16_t *pal = gs_tile_pal;

    for (int dy = dy0; dy < dy1; dy++) {
        int ly = dy - dst_y;
        uint16_t *row = b->pixels + (dy - b->y0) * GS_SCREEN_W;
        for (int dx = dx0; dx < dx1; dx++) {
            int lx = dx - dst_x;
            int sx, sy;
            switch (angle_deg) {
                case 90u:  sx = ly; sy = (GS_TILE_PX - 1) - lx; break;
                case 180u: sx = (GS_TILE_PX - 1) - lx; sy = (GS_TILE_PX - 1) - ly; break;
                case 270u: sx = (GS_TILE_PX - 1) - ly; sy = lx; break;
                default:   sx = lx; sy = ly; break;
            }
            uint8_t idx = src[sy * GS_TILE_PX + sx];
            if (idx != 0u) {
                uint16_t col = pal[idx];
                row[dx] = (alpha32 >= 32u) ? col : blend565(row[dx], col, alpha32);
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * 32x32 Player Frame Decode & Cardinal / Arbitrary-Angle Blitter
 * ------------------------------------------------------------------------- */
static void decode_player_frame(uint8_t char_id, uint8_t frame_idx) {
    if (char_id >= GS_NUM_CHARS) char_id = 0;
    if (frame_idx >= GS_PLAYER_FRAMES) frame_idx = 0;
    if (s_cached_char == (int16_t)char_id && s_cached_frame == (int16_t)frame_idx) return;

    const GsPlayerSheet *sh = &gs_player_sheets[char_id];
    const uint8_t *p = sh->rle + sh->frame_offs[frame_idx];
    uint8_t *dst = s_player_scratch;
    int pos = 0;
    const int total = GS_PLAYER_PX * GS_PLAYER_PX;

    while (pos < total) {
        uint8_t cmd = *p++;
        if (cmd < 0x80u) {
            int cnt = (int)cmd + 1;
            if (pos + cnt > total) cnt = total - pos;
            memset(dst + pos, 0, (size_t)cnt);
            pos += cnt;
        } else if (cmd < 0xC0u) {
            int cnt = (int)(cmd & 0x3Fu) + 1;
            uint8_t val = *p++;
            if (pos + cnt > total) cnt = total - pos;
            memset(dst + pos, val, (size_t)cnt);
            pos += cnt;
        } else {
            int cnt = (int)(cmd & 0x3Fu) + 1;
            if (pos + cnt > total) cnt = total - pos;
            memcpy(dst + pos, p, (size_t)cnt);
            p += cnt;
            pos += cnt;
        }
    }
    s_cached_char = (int16_t)char_id;
    s_cached_frame = (int16_t)frame_idx;
}

void gs_gfx_draw_player(const GsBand *b, uint8_t char_id, uint8_t frame_idx,
                        int dst_x, int dst_y, float angle_deg, bool flip_y, uint8_t alpha32) {
    if (alpha32 == 0u) return;
    if (char_id >= GS_NUM_CHARS) char_id = 0;

    /* Normalize angle to [0, 360) */
    while (angle_deg < 0.0f)    angle_deg += 360.0f;
    while (angle_deg >= 360.0f) angle_deg -= 360.0f;

    /* Check cardinal fast path */
    int card = -1;
    if (angle_deg < 0.5f || angle_deg > 359.5f)        card = 0;
    else if (angle_deg > 89.5f && angle_deg < 90.5f)   card = 90;
    else if (angle_deg > 179.5f && angle_deg < 180.5f) card = 180;
    else if (angle_deg > 269.5f && angle_deg < 270.5f) card = 270;

    const uint16_t *pal = gs_player_sheets[char_id].pal;

    if (card >= 0) {
        if (dst_x >= GS_SCREEN_W || dst_x + GS_PLAYER_PX <= 0) return;
        int dy0 = dst_y < b->y0 ? b->y0 : dst_y;
        int dy1 = (dst_y + GS_PLAYER_PX) > b->y1 ? b->y1 : (dst_y + GS_PLAYER_PX);
        if (dy0 >= dy1) return;
        int dx0 = dst_x < 0 ? 0 : dst_x;
        int dx1 = (dst_x + GS_PLAYER_PX) > GS_SCREEN_W ? GS_SCREEN_W : (dst_x + GS_PLAYER_PX);
        if (dx0 >= dx1) return;

        decode_player_frame(char_id, frame_idx);
        for (int dy = dy0; dy < dy1; dy++) {
            int ly = dy - dst_y;
            uint16_t *row = b->pixels + (dy - b->y0) * GS_SCREEN_W;
            for (int dx = dx0; dx < dx1; dx++) {
                int lx = dx - dst_x;
                int sx, sy;
                switch (card) {
                    case 90:  sx = ly; sy = (GS_PLAYER_PX - 1) - lx; break;
                    case 180: sx = (GS_PLAYER_PX - 1) - lx; sy = (GS_PLAYER_PX - 1) - ly; break;
                    case 270: sx = (GS_PLAYER_PX - 1) - ly; sy = lx; break;
                    default:  sx = lx; sy = ly; break;
                }
                if (flip_y) sy = (GS_PLAYER_PX - 1) - sy;
                uint8_t idx = s_player_scratch[sy * GS_PLAYER_PX + sx];
                if (idx != 0u) {
                    uint16_t col = pal[idx];
                    row[dx] = (alpha32 >= 32u) ? col : blend565(row[dx], col, alpha32);
                }
            }
        }
        return;
    }

    /* Arbitrary angle inverse affine rotation (16.16 fixed-point) around center (15.5, 15.5) */
    const int pad = 8;
    int bx0 = dst_x - pad;
    int by0 = dst_y - pad;
    int bx1 = dst_x + GS_PLAYER_PX + pad;
    int by1 = dst_y + GS_PLAYER_PX + pad;
    if (bx0 < 0) bx0 = 0;
    if (bx1 > GS_SCREEN_W) bx1 = GS_SCREEN_W;
    if (by0 < b->y0) by0 = b->y0;
    if (by1 > b->y1) by1 = b->y1;
    if (bx0 >= bx1 || by0 >= by1) return;

    decode_player_frame(char_id, frame_idx);

    float rad = angle_deg * GS_DEG2RAD;
    float cs = cosf(rad);
    float sn = sinf(rad);
    int32_t ics = (int32_t)(cs * 65536.0f);
    int32_t isn = (int32_t)(sn * 65536.0f);
    int32_t cx_f = (dst_x << 16) + (16 << 16) - 32768;
    int32_t cy_f = (dst_y << 16) + (16 << 16) - 32768;
    const int32_t half_f = (16 << 16) - 32768;

    for (int dy = by0; dy < by1; dy++) {
        int32_t rdy = ((dy << 16) - cy_f) >> 8; /* 8.8 */
        int32_t rdx0 = (((bx0 << 16) - cx_f) >> 8);
        /* Inverse CW rotation by rad: sx = cx + dx*cos + dy*sin, sy = cy - dx*sin + dy*cos */
        int32_t ux = half_f + ((rdx0 * (ics >> 8)) + (rdy * (isn >> 8)));
        int32_t uy = half_f + ((-rdx0 * (isn >> 8)) + (rdy * (ics >> 8)));
        uint16_t *row = b->pixels + (dy - b->y0) * GS_SCREEN_W;

        for (int dx = bx0; dx < bx1; dx++) {
            int sx = (ux + 32768) >> 16;
            int sy = (uy + 32768) >> 16;
            if ((unsigned)sx < (unsigned)GS_PLAYER_PX && (unsigned)sy < (unsigned)GS_PLAYER_PX) {
                if (flip_y) sy = (GS_PLAYER_PX - 1) - sy;
                uint8_t idx = s_player_scratch[sy * GS_PLAYER_PX + sx];
                if (idx != 0u) {
                    uint16_t col = pal[idx];
                    row[dx] = (alpha32 >= 32u) ? col : blend565(row[dx], col, alpha32);
                }
            }
            ux += ics;
            uy -= isn;
        }
    }
}

/* -------------------------------------------------------------------------
 * Procedural Title Rotating Track Wheel (matches floor.png / static16.png)
 * ------------------------------------------------------------------------- */
void gs_gfx_draw_menu_wheel(const GsBand *b, float wheel_angle_deg, int cx, int cy, int r_outer, int r_inner) {
    int y0 = cy - r_outer;
    int y1 = cy + r_outer + 1;
    if (y0 < b->y0) y0 = b->y0;
    if (y1 > b->y1) y1 = b->y1;
    if (y0 >= y1) return;

    int r_out_sq = r_outer * r_outer;
    int r_in_sq  = r_inner * r_inner;
    float thickness = (float)(r_outer - r_inner);

    for (int y = y0; y < y1; y++) {
        int dy = y - cy;
        int dy2 = dy * dy;
        if (dy2 > r_out_sq) continue;
        int span = (int)sqrtf((float)(r_out_sq - dy2)) + 1;
        int x0 = cx - span;
        int x1 = cx + span;
        if (x0 < 0) x0 = 0;
        if (x1 > GS_SCREEN_W) x1 = GS_SCREEN_W;
        uint16_t *row = b->pixels + (y - b->y0) * GS_SCREEN_W;

        for (int x = x0; x < x1; x++) {
            int dx = x - cx;
            int d2 = dx * dx + dy2;
            if (d2 > r_out_sq || d2 < r_in_sq) continue;
            float dist = sqrtf((float)d2);
            float t = (dist - (float)r_inner) / thickness; /* 0=inner edge, 1=outer edge */

            uint16_t col;
            if (t < 0.08f || t > 0.92f) {
                col = GS_RGB565(175, 182, 190); /* outer metallic bevel */
            } else if (t < 0.16f || t > 0.84f) {
                col = GS_RGB565(245, 250, 255); /* bright white specular rim */
            } else if (t < 0.25f || t > 0.75f) {
                col = GS_RGB565(28, 136, 245);  /* electric blue neon rail */
            } else {
                /* Segmented metallic core blocks repeating every 3.913 deg */
                float ang = atan2f((float)dy, (float)dx) * GS_RAD2DEG - wheel_angle_deg;
                float seg = ang / 7.826f;
                float frac = seg - floorf(seg);
                if (frac < 0.14f) {
                    col = GS_RGB565(25, 28, 34); /* dark segment notch */
                } else if (frac < 0.22f) {
                    col = GS_RGB565(130, 138, 148);
                } else {
                    int shade = (int)(62.0f + 42.0f * sinf((t - 0.25f) * (GS_PI / 0.5f)));
                    col = GS_RGB565((uint8_t)shade, (uint8_t)(shade + 4), (uint8_t)(shade + 8));
                }
            }
            row[x] = col;
        }
    }
}

/* -------------------------------------------------------------------------
 * Proportional 1-Bit Bitmap Font Renderer
 * ------------------------------------------------------------------------- */
#if NP_TEXT_EXTRA
/* In another language: a letter at a time (UTF-8), French ones from assets/gs_fontx.h (tools/fontx.py), Chinese ones
 * from the 12-pixel font, centred on the line. */
#include "assets/gs_fontx.h"
static int font_index(const GsFont *font) {
    return font == &gs_font_tiny ? 0 : font == &gs_font_small ? 1 : font == &gs_font_medium ? 2 : 3;
}
/* s's next letter: its glyph and bitmap, or NULL for a Chinese one (*cp its code) */
static const GsGlyph *letter(const GsFont *font, const char **s, uint32_t *cp, const uint8_t **bitmap) {
    uint32_t c = np_utf8(s);
    if (c == 0xA0u) c = ' ';   /* (no-break space) */
    *cp = c;
    *bitmap = gs_font_bitmap;
    if (c >= 32u && c <= 126u) return &font->glyphs[c - 32u];
    for (int k = 0; k < FX_N; k++)
        if (fx_codes[k] == c) return *bitmap = fx_bits, &fx_glyphs[font_index(font)][k];
    if (np_xglyph(c)) return NULL;
    return &font->glyphs['?' - 32u];
}
static int line_width(const GsFont *font, const char *s, const char *end) {
    int w = 0;
    while (s < end) {
        uint32_t cp;
        const uint8_t *bm;
        const GsGlyph *g = letter(font, &s, &cp, &bm);
        w += g ? g->adv : np_xadvance(cp, 1);
    }
    return w;
}

int gs_gfx_text_width(const GsFont *font, const char *text) {
    int max_w = 0;
    const char *p = text;
    while (*p) {
        const char *nl = p;
        while (*nl && *nl != '\n') nl++;
        int lw = line_width(font, p, nl);
        if (lw > max_w) max_w = lw;
        p = (*nl == '\n') ? (nl + 1) : nl;
    }
    return max_w;
}

static void draw_glyph(const GsBand *b, const uint8_t *bitmap, const GsGlyph *g, int gx, int gy, uint16_t color) {
    if (g->w == 0u || g->h == 0u) return;
    int px = gx + g->xoff;
    int py = gy + g->yoff;
    if (px >= GS_SCREEN_W || px + (int)g->w <= 0) return;
    int sy0 = b->y0 - py;
    if (sy0 < 0) sy0 = 0;
    int sy1 = b->y1 - py;
    if (sy1 > (int)g->h) sy1 = (int)g->h;
    if (sy0 >= sy1) return;

    int row_bytes = ((int)g->w + 7) >> 3;
    const uint8_t *bits = bitmap + g->bit_offset;

    for (int sy = sy0; sy < sy1; sy++) {
        uint16_t *dst = b->pixels + (py + sy - b->y0) * GS_SCREEN_W;
        const uint8_t *brow = bits + sy * row_bytes;
        for (int sx = 0; sx < (int)g->w; sx++) {
            int dx = px + sx;
            if ((unsigned)dx >= (unsigned)GS_SCREEN_W) continue;
            if ((brow[sx >> 3] & (uint8_t)(0x80u >> (sx & 7))) != 0u) {
                dst[dx] = color;
            }
        }
    }
}

typedef struct {
    const GsBand *b;
    uint16_t color;
} XPen;
static void xpen(int x, int y, void *ctx) {
    const XPen *p = (const XPen *)ctx;
    if ((unsigned)x < (unsigned)GS_SCREEN_W && y >= p->b->y0 && y < p->b->y1)
        p->b->pixels[(y - p->b->y0) * GS_SCREEN_W + x] = p->color;
}

void gs_gfx_draw_text(const GsBand *b, const GsFont *font, const char *text,
                      int x, int y, int max_w, GsTextAlign align,
                      uint16_t color, bool shadow, uint16_t shadow_col) {
    if (!text) return;
    const char *p = text;
    int cy = y;
    int lh = (int)font->line_height;
    XPen pen = {b, color}, spen = {b, shadow_col};

    while (*p) {
        const char *nl = p;
        bool cjk = false;   /* (a Chinese line a little apart from the next) */
        while (*nl && *nl != '\n') cjk |= (unsigned char)*nl++ >= 0xE3u;

        if (cy + lh + 4 > b->y0 && cy - 4 < b->y1) {
            int lw = line_width(font, p, nl);
            int cx = x;
            if (align == GS_ALIGN_CENTER && max_w > 0) cx = x + (max_w - lw) / 2;
            else if (align == GS_ALIGN_RIGHT && max_w > 0) cx = x + max_w - lw;

            const char *s = p;
            while (s < nl) {
                uint32_t cp;
                const uint8_t *bm;
                const GsGlyph *g = letter(font, &s, &cp, &bm);
                if (g) {
                    if (shadow) draw_glyph(b, bm, g, cx + 1, cy + 1, shadow_col);
                    draw_glyph(b, bm, g, cx, cy, color);
                    cx += g->adv;
                } else {
                    int top = cy + (lh - 12) / 2;
                    if (shadow) np_xdraw(cp, cx + 1, top + 1, 1, xpen, &spen);
                    cx += np_xdraw(cp, cx, top, 1, xpen, &pen);
                }
            }
        }
        cy += cjk && lh < 14 ? 14 : lh;
        p = (*nl == '\n') ? (nl + 1) : nl;
    }
}

#else
static int line_width(const GsFont *font, const char *s, const char *end) {
    int w = 0;
    while (s < end) {
        unsigned char ch = (unsigned char)*s++;
        if (ch < 32u || ch > 126u) ch = '?';
        w += font->glyphs[ch - 32u].adv;
    }
    return w;
}

int gs_gfx_text_width(const GsFont *font, const char *text) {
    int max_w = 0;
    const char *p = text;
    while (*p) {
        const char *nl = p;
        while (*nl && *nl != '\n') nl++;
        int lw = line_width(font, p, nl);
        if (lw > max_w) max_w = lw;
        p = (*nl == '\n') ? (nl + 1) : nl;
    }
    return max_w;
}

static void draw_glyph(const GsBand *b, const uint8_t *bitmap, const GsGlyph *g, int gx, int gy, uint16_t color) {
    if (g->w == 0u || g->h == 0u) return;
    int px = gx + g->xoff;
    int py = gy + g->yoff;
    if (px >= GS_SCREEN_W || px + (int)g->w <= 0) return;
    int sy0 = b->y0 - py;
    if (sy0 < 0) sy0 = 0;
    int sy1 = b->y1 - py;
    if (sy1 > (int)g->h) sy1 = (int)g->h;
    if (sy0 >= sy1) return;

    int row_bytes = ((int)g->w + 7) >> 3;
    const uint8_t *bits = bitmap + g->bit_offset;

    for (int sy = sy0; sy < sy1; sy++) {
        uint16_t *dst = b->pixels + (py + sy - b->y0) * GS_SCREEN_W;
        const uint8_t *brow = bits + sy * row_bytes;
        for (int sx = 0; sx < (int)g->w; sx++) {
            int dx = px + sx;
            if ((unsigned)dx >= (unsigned)GS_SCREEN_W) continue;
            if ((brow[sx >> 3] & (uint8_t)(0x80u >> (sx & 7))) != 0u) {
                dst[dx] = color;
            }
        }
    }
}

void gs_gfx_draw_text(const GsBand *b, const GsFont *font, const char *text,
                      int x, int y, int max_w, GsTextAlign align,
                      uint16_t color, bool shadow, uint16_t shadow_col) {
    if (!text) return;
    const char *p = text;
    int cy = y;
    int lh = (int)font->line_height;

    while (*p) {
        const char *nl = p;
        while (*nl && *nl != '\n') nl++;

        if (cy + lh > b->y0 && cy < b->y1) {
            int lw = line_width(font, p, nl);
            int cx = x;
            if (align == GS_ALIGN_CENTER && max_w > 0) cx = x + (max_w - lw) / 2;
            else if (align == GS_ALIGN_RIGHT && max_w > 0) cx = x + max_w - lw;

            const char *s = p;
            while (s < nl) {
                unsigned char ch = (unsigned char)*s++;
                if (ch < 32u || ch > 126u) ch = '?';
                const GsGlyph *g = &font->glyphs[ch - 32u];
                if (shadow) {
                    draw_glyph(b, gs_font_bitmap, g, cx + 1, cy + 1, shadow_col);
                }
                draw_glyph(b, gs_font_bitmap, g, cx, cy, color);
                cx += g->adv;
            }
        }
        cy += lh;
        p = (*nl == '\n') ? (nl + 1) : nl;
    }
}

#endif

/* -------------------------------------------------------------------------
 * Zero-stdio Formatting Helpers
 * ------------------------------------------------------------------------- */
void gs_fmt_fill(char *out, int size, const char *tmpl, const char *a, const char *b) {
    int n = 0;
    while (*tmpl && n < size - 1) {
        if (tmpl[0] == '%' && tmpl[1] == 's') {
            const char *v = a ? a : "";
            a = b;
            b = NULL;
            while (*v && n < size - 1) out[n++] = *v++;
            tmpl += 2;
        } else {
            out[n++] = *tmpl++;
        }
    }
    out[n] = '\0';
}

void gs_fmt_int(char *buf, int val) {
    char tmp[16];
    int n = 0;
    int pos = 0;
    unsigned int u;
    if (val < 0) {
        buf[pos++] = '-';
        u = (unsigned int)(-(val + 1)) + 1u;
    } else {
        u = (unsigned int)val;
    }
    if (u == 0u) {
        tmp[n++] = '0';
    } else {
        while (u > 0u && n < 15) {
            tmp[n++] = (char)('0' + (u % 10u));
            u /= 10u;
        }
    }
    while (n > 0) {
        buf[pos++] = tmp[--n];
    }
    buf[pos] = '\0';
}

void gs_fmt_float2(char *buf, float val) {
    if (val < 0.0f) val = 0.0f;
    int hundredths = (int)(val * 100.0f + 0.5f);
    int whole = hundredths / 100;
    int frac = hundredths % 100;
    gs_fmt_int(buf, whole);
    if (frac == 0) return;
    size_t len = strlen(buf);
    buf[len++] = '.';
    buf[len++] = (char)('0' + (frac / 10));
    buf[len++] = (char)('0' + (frac % 10));
    buf[len] = '\0';
}

void gs_fmt_time(char *buf, float seconds) {
    if (seconds <= 0.0f) {
        strcpy(buf, T("<None>"));
        return;
    }
    int total_cs = (int)(seconds * 100.0f);
    int cs = total_cs % 100;
    int total_s = total_cs / 100;
    int s = total_s % 60;
    int total_m = total_s / 60;
    int m = total_m % 60;
    int h = total_m / 60;

    int pos = 0;
    if (h > 0) {
        gs_fmt_int(buf, h);
        pos = (int)strlen(buf);
        buf[pos++] = ':';
        buf[pos++] = (char)('0' + (m / 10));
        buf[pos++] = (char)('0' + (m % 10));
        buf[pos++] = ':';
        buf[pos++] = (char)('0' + (s / 10));
        buf[pos++] = (char)('0' + (s % 10));
        buf[pos] = '\0';
    } else {
        gs_fmt_int(buf, m);
        pos = (int)strlen(buf);
        buf[pos++] = ':';
        buf[pos++] = (char)('0' + (s / 10));
        buf[pos++] = (char)('0' + (s % 10));
        buf[pos++] = '.';
        buf[pos++] = (char)('0' + (cs / 10));
        buf[pos++] = (char)('0' + (cs % 10));
        buf[pos] = '\0';
    }
}
