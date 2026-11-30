#!/usr/bin/env python3
"""
G-Switch 2 Sprite & Font Asset Converter

Converts the web build's assets/images/**/*.png and assets/data/*.ttf (or .woff)
into compact const RGB565-paletted + row-RLE C tables in src/assets/.

Usage:
    python3 tools/convert_assets.py <assets_dir> [out_dir]

Where <assets_dir> contains images/ and data/ from the G-Switch 2 web build,
and [out_dir] defaults to games/gswitch2/src/assets.
"""

import os
import sys
from PIL import Image, ImageFont, ImageDraw

GAME_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
ASSETS_DIR = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(GAME_DIR, "raw", "game", "assets")
IMG_DIR = os.path.join(ASSETS_DIR, "images")
FONT_DIR = os.path.join(ASSETS_DIR, "data")
OUT_DIR = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else os.path.join(GAME_DIR, "src", "assets")


def rgb_to_565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def downscale_rgba_premul(im: Image.Image, target_w: int, target_h: int) -> Image.Image:
    """Premultiplied-alpha high-quality downscale to prevent dark/white fringe halos."""
    rgba = im.convert("RGBA")
    if rgba.size == (target_w, target_h):
        return rgba
    w, h = rgba.size
    pix = rgba.load()
    pre = Image.new("RGBA", (w, h))
    pp = pre.load()
    for y in range(h):
        for x in range(w):
            r, g, b, a = pix[x, y]
            pp[x, y] = ((r * a + 127) // 255, (g * a + 127) // 255, (b * a + 127) // 255, a)
    res = pre.resize((target_w, target_h), Image.Resampling.LANCZOS)
    rp = res.load()
    out = Image.new("RGBA", (target_w, target_h))
    op = out.load()
    for y in range(target_h):
        for x in range(target_w):
            r, g, b, a = rp[x, y]
            if a == 0:
                op[x, y] = (0, 0, 0, 0)
            else:
                op[x, y] = (
                    min(255, (r * 255 + a // 2) // a),
                    min(255, (g * 255 + a // 2) // a),
                    min(255, (b * 255 + a // 2) // a),
                    a,
                )
    return out


def quantize_images_rgba(images: list, max_colors: int = 255, alpha_thresh: int = 100):
    """
    Quantize a list of RGBA PIL Images onto a single shared RGB565 palette.
    Index 0 is ALWAYS transparent. Opaque colors occupy 1..N (N <= max_colors).
    Returns: (palette_rgb565_list, list_of_indexed_bytearrays)
    """
    # Collect all opaque pixels into a strip image for Pillow MEDIANCUT quantization
    opaque_pixels = []
    for im in images:
        w, h = im.size
        pix = im.load()
        for y in range(h):
            for x in range(w):
                r, g, b, a = pix[x, y]
                if a >= alpha_thresh:
                    opaque_pixels.append((r, g, b))

    if not opaque_pixels:
        return [0], [bytearray(im.size[0] * im.size[1]) for im in images]

    # Check if unique RGB565 colors already <= max_colors
    unique_rgb = {}
    for r, g, b in opaque_pixels:
        c565 = rgb_to_565(r, g, b)
        if c565 not in unique_rgb:
            unique_rgb[c565] = (r, g, b)

    if len(unique_rgb) <= max_colors:
        pal565 = [0] + sorted(unique_rgb.keys())
        c565_to_idx = {c: i for i, c in enumerate(pal565) if i > 0}
        indexed_list = []
        for im in images:
            w, h = im.size
            pix = im.load()
            buf = bytearray(w * h)
            for y in range(h):
                row_off = y * w
                for x in range(w):
                    r, g, b, a = pix[x, y]
                    if a >= alpha_thresh:
                        buf[row_off + x] = c565_to_idx[rgb_to_565(r, g, b)]
            indexed_list.append(buf)
        return pal565, indexed_list

    # Quantize with Pillow MEDIANCUT
    n_pix = len(opaque_pixels)
    strip_w = min(n_pix, 1024)
    strip_h = (n_pix + strip_w - 1) // strip_w
    strip = Image.new("RGB", (strip_w, strip_h), opaque_pixels[0])
    strip.putdata(opaque_pixels + [opaque_pixels[-1]] * (strip_w * strip_h - n_pix))
    q = strip.quantize(colors=max_colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    raw_pal = q.getpalette()[: max_colors * 3]
    pal_rgb = [(raw_pal[i * 3], raw_pal[i * 3 + 1], raw_pal[i * 3 + 2]) for i in range(max_colors)]

    # Build palette image for fast Pillow nearest-color mapping
    # Repeat pal_rgb[0] in unused slots so Pillow never emits an index >= len(pal_rgb)
    pal_img = Image.new("P", (1, 1))
    flat_pal = []
    for r, g, b in pal_rgb:
        flat_pal.extend([r, g, b])
    while len(flat_pal) < 768:
        flat_pal.extend(pal_rgb[0])
    pal_img.putpalette(flat_pal)

    pal565 = [0] + [rgb_to_565(r, g, b) for r, g, b in pal_rgb]
    max_valid = len(pal_rgb) - 1
    indexed_list = []
    for im in images:
        w, h = im.size
        mapped = im.convert("RGB").quantize(palette=pal_img, dither=Image.Dither.NONE)
        mp = mapped.load()
        ap = im.load()
        buf = bytearray(w * h)
        for y in range(h):
            row_off = y * w
            for x in range(w):
                if ap[x, y][3] >= alpha_thresh:
                    idx = mp[x, y]
                    if idx > max_valid:
                        idx = 0
                    buf[row_off + x] = idx + 1
        indexed_list.append(buf)
    return pal565, indexed_list


def quantize_images_rgba_alpha(images: list, max_colors: int = 48, alpha_thresh: int = 16):
    """
    Quantize RGBA PIL Images onto a shared RGBA palette preserving per-entry alpha32 (1..32).
    Index 0 is ALWAYS fully transparent (alpha32 = 0).
    Uses exact palette if unique (RGB565, alpha32) <= max_colors, else 4D median-cut.
    Returns: (pal565_list, alpha32_list, list_of_indexed_bytearrays)
    """
    counts = {}
    for im in images:
        w, h = im.size
        pix = im.load()
        for y in range(h):
            for x in range(w):
                r, g, b, a = pix[x, y]
                if a >= alpha_thresh:
                    a32 = max(1, min(32, (a * 32 + 127) // 255))
                    key = (r & 0xF8, g & 0xFC, b & 0xF8, a32)
                    counts[key] = counts.get(key, 0) + 1

    if not counts:
        return [0], [0], [bytearray(im.size[0] * im.size[1]) for im in images]

    if len(counts) <= max_colors:
        entries = sorted(counts.keys())
    else:
        # 4D Median-Cut over weighted (r, g, b, a32*8) histogram buckets
        boxes = [list(counts.items())]
        while len(boxes) < max_colors:
            best_bi = -1
            best_span = -1
            best_ch = 0
            for bi, box in enumerate(boxes):
                if len(box) <= 1:
                    continue
                for ch in range(4):
                    scale = 8 if ch == 3 else 1
                    vals = [k[ch] * scale for k, _ in box]
                    span = max(vals) - min(vals)
                    if span > best_span:
                        best_span = span
                        best_bi = bi
                        best_ch = ch
            if best_bi < 0 or best_span <= 0:
                break
            box = boxes.pop(best_bi)
            box.sort(key=lambda kv: kv[0][best_ch])
            total_w = sum(w for _, w in box)
            acc = 0
            split = 1
            for i, (_, wt) in enumerate(box):
                acc += wt
                if acc * 2 >= total_w:
                    split = max(1, min(len(box) - 1, i + 1))
                    break
            boxes.append(box[:split])
            boxes.append(box[split:])

        entries = []
        for box in boxes:
            tw = sum(wt for _, wt in box)
            mr = int(round(sum(k[0] * wt for k, wt in box) / tw))
            mg = int(round(sum(k[1] * wt for k, wt in box) / tw))
            mb = int(round(sum(k[2] * wt for k, wt in box) / tw))
            ma = max(1, min(32, int(round(sum(k[3] * wt for k, wt in box) / tw))))
            entries.append((mr, mg, mb, ma))

    pal565 = [0] + [rgb_to_565(r, g, b) for r, g, b, _ in entries]
    alpha32 = [0] + [a32 for _, _, _, a32 in entries]

    # Cache nearest lookup for each quantized (r5, g6, b5, a32)
    lut = {}
    for k in counts:
        kr, kg, kb, ka = k
        best_i = 1
        best_d = 1 << 30
        for idx, (er, eg, eb, ea) in enumerate(entries, start=1):
            dr = kr - er
            dg = kg - eg
            db = kb - eb
            da = (ka - ea) * 8
            d = dr * dr + dg * dg + db * db + da * da
            if d < best_d:
                best_d = d
                best_i = idx
        lut[k] = best_i

    indexed_list = []
    for im in images:
        w, h = im.size
        pix = im.load()
        buf = bytearray(w * h)
        for y in range(h):
            row_off = y * w
            for x in range(w):
                r, g, b, a = pix[x, y]
                if a >= alpha_thresh:
                    a32 = max(1, min(32, (a * 32 + 127) // 255))
                    buf[row_off + x] = lut[(r & 0xF8, g & 0xFC, b & 0xF8, a32)]
        indexed_list.append(buf)
    return pal565, alpha32, indexed_list


def encode_row_rle(buf: bytearray, w: int, h: int):
    """
    Encode indexed w*h buffer using 3-way row-indexed RLE:
      0x00..0x7F : skip (cmd + 1) transparent (0) pixels (1..128)
      0x80..0xBF : repeat next byte (cmd - 0x80 + 1) times (1..64)
      0xC0..0xFF : copy next (cmd - 0xC0 + 1) literal bytes (1..64)
    Returns: (rle_bytes: bytearray, row_offsets: list[int])
    """
    out = bytearray()
    row_offsets = []
    for y in range(h):
        row_offsets.append(len(out))
        row = buf[y * w : (y + 1) * w]
        x = 0
        while x < w:
            v = row[x]
            if v == 0:
                run = 1
                while x + run < w and row[x + run] == 0 and run < 128:
                    run += 1
                out.append(run - 1)
                x += run
            else:
                # Check for solid run >= 3
                run = 1
                while x + run < w and row[x + run] == v and run < 64:
                    run += 1
                if run >= 3:
                    out.append(0x80 | (run - 1))
                    out.append(v)
                    x += run
                else:
                    # Literal run of non-zero bytes until zero or >=3 repeat
                    lit_start = x
                    lit_len = 0
                    while x < w and lit_len < 64:
                        cur = row[x]
                        if cur == 0:
                            break
                        if x + 2 < w and row[x + 1] == cur and row[x + 2] == cur:
                            break
                        x += 1
                        lit_len += 1
                    out.append(0xC0 | (lit_len - 1))
                    out.extend(row[lit_start : lit_start + lit_len])

        # Verify exact round-trip decode for this row!
        dec = bytearray()
        pos = row_offsets[-1]
        while pos < len(out):
            cmd = out[pos]
            pos += 1
            if cmd < 0x80:
                dec.extend(b"\x00" * (cmd + 1))
            elif cmd < 0xC0:
                cnt = (cmd & 0x3F) + 1
                val = out[pos]
                pos += 1
                dec.extend(bytes([val]) * cnt)
            else:
                cnt = (cmd & 0x3F) + 1
                dec.extend(out[pos : pos + cnt])
                pos += cnt
        assert dec == row, f"RLE roundtrip mismatch on row {y}"
    return out, row_offsets


def load_png(rel_path: str) -> Image.Image:
    return Image.open(os.path.join(IMG_DIR, rel_path)).convert("RGBA")


def build_sprites():
    stats = {}

    # ------------------------------------------------------------------
    # 1. Straight & Animated 18x18 Tiles (uncompressed 8-bit, shared 255-color pal)
    # ------------------------------------------------------------------
    tile_frames_rgba = []
    tile_frame_info = []  # (name, start_frame, num_frames)

    single_tiles = [
        ("STATIC1", "static1.png"),
        ("STATIC7", "static7.png"),
        ("STATIC10", "static10.png"),
        ("STATIC30", "static30.png"),
        ("STATIC31", "static31.png"),
        ("STATIC32", "static32.png"),
        ("STATIC34", "static34.png"),
        ("STATIC35", "static35.png"),
        ("STATIC36", "static36.png"),
        ("STATIC37", "static37.png"),
        ("LIGHTBEAM", "light_beam.png"),
    ]
    for cname, fname in single_tiles:
        im = downscale_rgba_premul(load_png(fname), 18, 18)
        tile_frame_info.append((cname, len(tile_frames_rgba), 1))
        tile_frames_rgba.append(im)

    # static2.png: 108x36 = 3 frames of 36x36 -> 18x18
    im = load_png("static2.png")
    tile_frame_info.append(("STATIC2", len(tile_frames_rgba), 3))
    for i in range(3):
        tile_frames_rgba.append(downscale_rgba_premul(im.crop((i * 36, 0, (i + 1) * 36, 36)), 18, 18))

    # static22.png: 144x36 = 4 frames of 36x36 -> 18x18
    im = load_png("static22.png")
    tile_frame_info.append(("STATIC22", len(tile_frames_rgba), 4))
    for i in range(4):
        tile_frames_rgba.append(downscale_rgba_premul(im.crop((i * 36, 0, (i + 1) * 36, 36)), 18, 18))

    # orb.png: 180x180 = 5x5 grid of 36x36, 22 active frames -> 18x18
    im = load_png("orb.png")
    tile_frame_info.append(("ORB", len(tile_frames_rgba), 22))
    for i in range(22):
        cx, cy = (i % 5) * 36, (i // 5) * 36
        tile_frames_rgba.append(downscale_rgba_premul(im.crop((cx, cy, cx + 36, cy + 36)), 18, 18))

    tile_pal, tile_indexed = quantize_images_rgba(tile_frames_rgba, max_colors=255, alpha_thresh=90)
    tile_raw_blob = bytearray()
    for buf in tile_indexed:
        tile_raw_blob.extend(buf)
    stats["tiles_18x18"] = len(tile_raw_blob) + len(tile_pal) * 2

    # ------------------------------------------------------------------
    # 2. Curved Quarter-Circle Tracks (static15..18 at 0.5x, row-RLE, shared 127-color pal)
    # ------------------------------------------------------------------
    round_specs = [
        ("STATIC15", "static15.png", 234),
        ("STATIC16", "static16.png", 54),
        ("STATIC17", "static17.png", 108),
        ("STATIC18", "static18.png", 162),
    ]
    round_imgs = [downscale_rgba_premul(load_png(fn), sz, sz) for _, fn, sz in round_specs]
    round_pal, round_indexed = quantize_images_rgba(round_imgs, max_colors=127, alpha_thresh=90)
    round_rles = []
    round_bytes = len(round_pal) * 2
    for (cname, _, sz), buf in zip(round_specs, round_indexed):
        rle, offs = encode_row_rle(buf, sz, sz)
        round_rles.append((cname, sz, sz, rle, offs))
        round_bytes += len(rle) + len(offs) * 2
    stats["curved_tracks"] = round_bytes

    # ------------------------------------------------------------------
    # 3. 8 Player Characters (37 frames each, 32x32, per-character 95-color pal, row-RLE)
    #    Each frame is 32x32; store flat RLE stream + frame_offset[37] (no row offsets needed
    #    since players decode whole 32x32 frame into 1 KB scratch buffer for fast rotation!)
    # ------------------------------------------------------------------
    player_files = [
        "player.png",
        "player_2.png",
        "player_3.png",
        "player_4.png",
        "player_5.png",
        "player_6.png",
        "player_7.png",
        "player_8.png",
    ]
    player_pals = []
    player_rle_blobs = []
    player_frame_offs = []
    player_total_bytes = 0
    for pf in player_files:
        sheet = load_png(pf)
        frames = []
        for fi in range(37):
            cx, cy = (fi % 8) * 64, (fi // 8) * 64
            frames.append(downscale_rgba_premul(sheet.crop((cx, cy, cx + 64, cy + 64)), 32, 32))
        pal, idxs = quantize_images_rgba(frames, max_colors=95, alpha_thresh=95)
        blob = bytearray()
        foffs = []
        for buf in idxs:
            foffs.append(len(blob))
            rle, _ = encode_row_rle(buf, 32, 32)
            blob.extend(rle)
        player_pals.append(pal)
        player_rle_blobs.append(blob)
        player_frame_offs.append(foffs)
        player_total_bytes += len(pal) * 2 + len(blob) + len(foffs) * 4
    stats["players_8x37"] = player_total_bytes

    # ------------------------------------------------------------------
    # 4. Parallax Backgrounds (L4, L3, L2, L1 at 0.5x = 320px wide, row-RLE)
    # ------------------------------------------------------------------
    bg_specs = [
        ("BG_L4", "background/L4.png", 320, 153, False),
        ("BG_L3", "background/L3.png", 320, 122, True),
        ("BG_L2", "background/L2.png", 320, 120, True),
        ("BG_L1", "background/L1.png", 320, 113, True),
    ]
    bg_data = []
    bg_bytes = 0
    for cname, fn, tw, th, has_alpha in bg_specs:
        im = downscale_rgba_premul(load_png(fn), tw, th)
        pal, [buf] = quantize_images_rgba([im], max_colors=63, alpha_thresh=100 if has_alpha else 0)
        rle, offs = encode_row_rle(buf, tw, th)
        bg_data.append((cname, tw, th, pal, rle, offs))
        bg_bytes += len(pal) * 2 + len(rle) + len(offs) * 2
    stats["parallax_bgs"] = bg_bytes

    # ------------------------------------------------------------------
    # 5. Menu, Countdown & Story Portraits (row-RLE)
    # ------------------------------------------------------------------
    # Title logo (833x131 -> 320x50), Countdown 3/2/1/go (0.5x), Lone orb (14x14)
    ui_specs = [
        ("UI_TITLE", "menu/title.png", 320, 50, 48),
        ("UI_COUNT3", "3.png", 92, 40, 48),
        ("UI_COUNT2", "2.png", 92, 40, 48),
        ("UI_COUNT1", "1.png", 92, 40, 48),
        ("UI_COUNTGO", "go.png", 150, 40, 48),
        ("UI_LONE_ORB", "menu/lone_orb.png", 14, 14, 32),
    ]
    ui_data = []
    ui_bytes = 0
    for cname, fn, tw, th, maxc in ui_specs:
        im = downscale_rgba_premul(load_png(fn), tw, th)
        pal, [buf] = quantize_images_rgba([im], max_colors=maxc, alpha_thresh=90)
        rle, offs = encode_row_rle(buf, tw, th)
        ui_data.append((cname, tw, th, pal, rle, offs))
        ui_bytes += len(pal) * 2 + len(rle) + len(offs) * 2
    stats["ui_sprites"] = ui_bytes

    # ------------------------------------------------------------------
    # 5b. Authentic Translucent G-Switch 2 UI Sprites (GsAlphaRleSprite)
    # ------------------------------------------------------------------
    def load_crop(rel_path: str, crop_box, tw: int, th: int) -> Image.Image:
        im = load_png(rel_path)
        if crop_box is not None:
            im = im.crop(crop_box)
        return downscale_rgba_premul(im, tw, th)

    alpha_ui_specs = [
        # Slanted menu & modal buttons (frame 0 normal, frame 1 highlight)
        ("right_btn_0",       "menu/right_button.png",           (0,   0, 295,  75), 148,  38, 32),
        ("right_btn_1",       "menu/right_button.png",           (0,  75, 295, 150), 148,  38, 32),
        ("left_btn_0",        "menu/left_button.png",            (0,   0, 295,  75), 148,  38, 32),
        ("left_btn_1",        "menu/left_button.png",            (0,  75, 295, 150), 148,  38, 32),
        ("lone_btn_0",        "lone_button.png",                 (0,   0, 265,  79), 132,  40, 32),
        ("lone_btn_1",        "lone_button.png",                 (0,  79, 265, 158), 132,  40, 32),
        # Full-width modal & header & dialog plates
        ("generic_plate",     "generic_plate.png",               (0,   0, 680, 277), 320, 138, 32, 12),
        ("title_backdrop",    "title_backdrop.png",              (0,   0, 640,  67), 320,  34, 24, 12),
        ("dialog_left",       "dialog_plate_left.png",           (0,   0, 740, 172), 320,  86, 24, 12),
        ("dialog_right",      "dialog_plate_right.png",          (92,  0, 832, 172), 320,  86, 24, 12),
        # Level select cards
        ("level_card_0",      "menu/level_back_button.png",      (0,   0, 143, 268),  72, 134, 32, 12),
        ("level_card_1",      "menu/level_back_button.png",      (0, 268, 143, 536),  72, 134, 32, 12),
        ("level_inactive",    "menu/level_back_inactive.png",    None,                72, 134, 24, 12),
        # Multiplayer setup elements
        ("multi_num_bg",      "menu/multi_numbers_backdrop.png", (0,   0, 616,  87), 308,  40, 16, 12),
        ("num_btn",           "menu/number_button.png",          None,                24,  24, 16, 12),
        ("num_sel_btn",       "menu/number_selected_button.png", None,                24,  24, 24, 12),
        ("player_tab",        "menu/player_tab.png",             None,                32,  98, 16, 12),
        ("human_btn_0",       "menu/human_button.png",           (0,   0,  50,  50),  25,  25, 24, 12),
        ("human_btn_1",       "menu/human_button.png",           (0,  50,  50, 100),  25,  25, 24, 12),
        ("cpu_btn_0",         "menu/cpu_button.png",             (0,   0,  50,  50),  25,  25, 24, 12),
        ("cpu_btn_1",         "menu/cpu_button.png",             (0,  50,  50, 100),  25,  25, 24, 12),
        ("no_human",          "menu/no_human.png",               None,                25,  25, 16, 12),
        ("key_btn_0",         "menu/key_button.png",             (0,   0,  49,  50),  26,  26, 20, 12),
        ("key_btn_1",         "menu/key_button.png",             (0,  50,  49, 100),  26,  26, 20, 12),
        ("no_key",            "menu/no_key.png",                 None,                26,  26, 16, 12),
        ("key_small",         "menu/key_small.png",              None,                26,  18, 16, 12),
        ("play_against",      "menu/play_against_back.png",      None,               128,  20, 20, 12),
        ("checkmark",         "menu/checkmark.png",              None,                21,  16, 20, 12),
        # Main menu char wheel selector & credits logo
        ("left_arrow",        "menu/left_arrow.png",             (0,   0,  29,  56),  15,  28, 16, 12),
        ("right_arrow",       "menu/right_arrow.png",            (0,   0,  29,  56),  15,  28, 16, 12),
        ("char_glow",         "menu/char_glow.png",              None,                33,  36, 24, 42),
        ("serius_logo",       "menu/serius_games_button.png",    (0,   0, 106,  66),  53,  33, 32, 12),
        # Multiplayer rankings panels & bars
        ("rank_player_back",  "multi_end/player_back.png",       None,                68,  16, 16, 12),
        ("rank_bar_left",     "multi_end/bar_left.png",          None,                52,  19, 24, 12),
        ("rank_bar_right",    "multi_end/bar_right.png",         None,                16,  18, 24, 12),
        ("rank_blue_sq",      "multi_end/blue_square.png",       None,                14,  16, 24, 12),
        ("rank_up_arrow",     "multi_end/up_arrow.png",          None,                12,  12, 20, 12),
        ("rank_down_arrow",   "multi_end/down_arrow.png",        None,                12,  11, 20, 12),
    ]
    alpha_ui_data = []
    alpha_ui_bytes = 0
    for spec in alpha_ui_specs:
        if len(spec) == 6:
            cname, fn, crop_box, tw, th, maxc = spec
            athresh = 12
        else:
            cname, fn, crop_box, tw, th, maxc, athresh = spec
        im = load_crop(fn, crop_box, tw, th)
        pal, a32, [buf] = quantize_images_rgba_alpha([im], max_colors=maxc, alpha_thresh=athresh)
        rle, offs = encode_row_rle(buf, tw, th)
        alpha_ui_data.append((cname, tw, th, pal, a32, rle, offs))
        alpha_ui_bytes += len(pal) * 2 + len(a32) + len(rle) + len(offs) * 2
    stats["ui_alpha_sprites"] = alpha_ui_bytes

    # 9 Story Portraits (0.5x ~74x118, 47 colors each, row-RLE)
    portrait_files = [f"portrait_char{i}.png" for i in range(8)] + ["portrait_mystery.png"]
    portrait_data = []
    portrait_bytes = 0
    for idx, fn in enumerate(portrait_files):
        raw = load_png(fn)
        tw = max(1, raw.size[0] // 2)
        th = max(1, raw.size[1] // 2)
        im = downscale_rgba_premul(raw, tw, th)
        pal, [buf] = quantize_images_rgba([im], max_colors=47, alpha_thresh=90)
        rle, offs = encode_row_rle(buf, tw, th)
        portrait_data.append((f"PORTRAIT_{idx}", tw, th, pal, rle, offs))
        portrait_bytes += len(pal) * 2 + len(rle) + len(offs) * 2
    stats["portraits_9"] = portrait_bytes

    # ------------------------------------------------------------------
    # Write gs_sprites_data.h and gs_sprites_data.c
    # ------------------------------------------------------------------
    h_path = os.path.join(OUT_DIR, "gs_sprites_data.h")
    with open(h_path, "w", encoding="utf-8") as f:
        f.write("""/* Auto-generated by tools/convert_assets.py: DO NOT EDIT BY HAND */
#ifndef GS_SPRITES_DATA_H
#define GS_SPRITES_DATA_H

#include <stdint.h>

#define GS_TILE_PX              18
#define GS_PLAYER_PX            32
#define GS_PLAYER_FRAMES        37
#define GS_NUM_CHARS            8
#define GS_NUM_PORTRAITS        9

/* Tile frame start offsets inside gs_tile_frames_data (each frame is 18*18 = 324 B) */
""")
        for cname, start, cnt in tile_frame_info:
            f.write(f"#define GS_TFRAME_{cname:10s}    {start}\n")
        f.write(f"#define GS_TFRAME_TOTAL         {len(tile_frames_rgba)}\n\n")
        f.write("""typedef struct {
    uint16_t w;
    uint16_t h;
    const uint16_t *pal;
    const uint8_t  *rle;
    const uint16_t *row_offs;
} GsRleSprite;

typedef struct {
    uint16_t w;
    uint16_t h;
    const uint16_t *pal;
    const uint8_t  *alpha32;
    const uint8_t  *rle;
    const uint16_t *row_offs;
} GsAlphaRleSprite;

typedef struct {
    const uint16_t *pal;
    const uint8_t  *rle;
    const uint32_t *frame_offs;
} GsPlayerSheet;

extern const uint16_t gs_tile_pal[];
extern const uint8_t  gs_tile_frames_data[];

extern const GsRleSprite gs_round_sprites[4]; /* 0:static15(234), 1:static16(54), 2:static17(108), 3:static18(162) */
extern const GsPlayerSheet gs_player_sheets[GS_NUM_CHARS];
extern const GsRleSprite gs_bg_sprites[4];    /* 0:L4, 1:L3, 2:L2, 3:L1 */
extern const GsRleSprite gs_ui_title;
extern const GsRleSprite gs_ui_count[4];      /* 0:3, 1:2, 2:1, 3:GO */
extern const GsRleSprite gs_ui_lone_orb;
extern const GsRleSprite gs_portraits[GS_NUM_PORTRAITS]; /* 0..7: char0..7, 8: mystery */

/* Authentic translucent G-Switch 2 UI sprites */
extern const GsAlphaRleSprite gs_ui_right_btn[2];
extern const GsAlphaRleSprite gs_ui_left_btn[2];
extern const GsAlphaRleSprite gs_ui_lone_btn[2];
extern const GsAlphaRleSprite gs_ui_generic_plate;
extern const GsAlphaRleSprite gs_ui_title_backdrop;
extern const GsAlphaRleSprite gs_ui_dialog_left;
extern const GsAlphaRleSprite gs_ui_dialog_right;
extern const GsAlphaRleSprite gs_ui_level_card[2];
extern const GsAlphaRleSprite gs_ui_level_inactive;
extern const GsAlphaRleSprite gs_ui_multi_num_bg;
extern const GsAlphaRleSprite gs_ui_num_btn;
extern const GsAlphaRleSprite gs_ui_num_sel_btn;
extern const GsAlphaRleSprite gs_ui_player_tab;
extern const GsAlphaRleSprite gs_ui_human_btn[2];
extern const GsAlphaRleSprite gs_ui_cpu_btn[2];
extern const GsAlphaRleSprite gs_ui_no_human;
extern const GsAlphaRleSprite gs_ui_key_btn[2];
extern const GsAlphaRleSprite gs_ui_no_key;
extern const GsAlphaRleSprite gs_ui_key_small;
extern const GsAlphaRleSprite gs_ui_play_against;
extern const GsAlphaRleSprite gs_ui_checkmark;
extern const GsAlphaRleSprite gs_ui_left_arrow;
extern const GsAlphaRleSprite gs_ui_right_arrow;
extern const GsAlphaRleSprite gs_ui_char_glow;
extern const GsAlphaRleSprite gs_ui_serius_logo;
extern const GsAlphaRleSprite gs_ui_rank_player_back;
extern const GsAlphaRleSprite gs_ui_rank_bar_left;
extern const GsAlphaRleSprite gs_ui_rank_bar_right;
extern const GsAlphaRleSprite gs_ui_rank_blue_sq;
extern const GsAlphaRleSprite gs_ui_rank_up_arrow;
extern const GsAlphaRleSprite gs_ui_rank_down_arrow;

#endif /* GS_SPRITES_DATA_H */
""")

    c_path = os.path.join(OUT_DIR, "gs_sprites_data.c")
    with open(c_path, "w", encoding="utf-8") as f:
        f.write('/* Auto-generated by tools/convert_assets.py: DO NOT EDIT BY HAND */\n')
        f.write('#include "gs_sprites_data.h"\n\n')

        def emit_u16(name, vals, static=True):
            qual = "static " if static else ""
            f.write(f"{qual}const uint16_t {name}[{len(vals)}] = {{\n")
            for i in range(0, len(vals), 12):
                f.write("    " + ", ".join(f"0x{v:04X}u" for v in vals[i : i + 12]) + ",\n")
            f.write("};\n\n")

        def emit_u32(name, vals, static=True):
            qual = "static " if static else ""
            f.write(f"{qual}const uint32_t {name}[{len(vals)}] = {{\n")
            for i in range(0, len(vals), 12):
                f.write("    " + ", ".join(f"{v}u" for v in vals[i : i + 12]) + ",\n")
            f.write("};\n\n")

        def emit_u8(name, vals, static=True):
            qual = "static " if static else ""
            f.write(f"{qual}const uint8_t {name}[{len(vals)}] = {{\n")
            for i in range(0, len(vals), 16):
                f.write("    " + ", ".join(f"0x{v:02X}u" for v in vals[i : i + 16]) + ",\n")
            f.write("};\n\n")

        # 1. Tiles
        emit_u16("gs_tile_pal", tile_pal, static=False)
        emit_u8("gs_tile_frames_data", tile_raw_blob, static=False)

        # 2. Curved tracks
        emit_u16("s_round_pal", round_pal)
        for i, (cname, w, h, rle, offs) in enumerate(round_rles):
            assert max(offs) < 65536
            emit_u8(f"s_round_rle_{i}", rle)
            emit_u16(f"s_round_off_{i}", offs)
        f.write("const GsRleSprite gs_round_sprites[4] = {\n")
        for i, (cname, w, h, _, _) in enumerate(round_rles):
            f.write(f"    {{ {w}, {h}, s_round_pal, s_round_rle_{i}, s_round_off_{i} }},\n")
        f.write("};\n\n")

        # 3. Players
        for i in range(8):
            emit_u16(f"s_player_pal_{i}", player_pals[i])
            emit_u8(f"s_player_rle_{i}", player_rle_blobs[i])
            emit_u32(f"s_player_foff_{i}", player_frame_offs[i])
        f.write("const GsPlayerSheet gs_player_sheets[GS_NUM_CHARS] = {\n")
        for i in range(8):
            f.write(f"    {{ s_player_pal_{i}, s_player_rle_{i}, s_player_foff_{i} }},\n")
        f.write("};\n\n")

        # 4. Parallax BGs
        for i, (cname, w, h, pal, rle, offs) in enumerate(bg_data):
            assert max(offs) < 65536
            emit_u16(f"s_bg_pal_{i}", pal)
            emit_u8(f"s_bg_rle_{i}", rle)
            emit_u16(f"s_bg_off_{i}", offs)
        f.write("const GsRleSprite gs_bg_sprites[4] = {\n")
        for i, (cname, w, h, _, _, _) in enumerate(bg_data):
            f.write(f"    {{ {w}, {h}, s_bg_pal_{i}, s_bg_rle_{i}, s_bg_off_{i} }},\n")
        f.write("};\n\n")

        # 5. UI Sprites
        for i, (cname, w, h, pal, rle, offs) in enumerate(ui_data):
            assert max(offs) < 65536
            emit_u16(f"s_ui_pal_{i}", pal)
            emit_u8(f"s_ui_rle_{i}", rle)
            emit_u16(f"s_ui_off_{i}", offs)
        f.write(f"const GsRleSprite gs_ui_title = {{ {ui_data[0][1]}, {ui_data[0][2]}, s_ui_pal_0, s_ui_rle_0, s_ui_off_0 }};\n")
        f.write("const GsRleSprite gs_ui_count[4] = {\n")
        for i in range(1, 5):
            f.write(f"    {{ {ui_data[i][1]}, {ui_data[i][2]}, s_ui_pal_{i}, s_ui_rle_{i}, s_ui_off_{i} }},\n")
        f.write("};\n")
        f.write(f"const GsRleSprite gs_ui_lone_orb = {{ {ui_data[5][1]}, {ui_data[5][2]}, s_ui_pal_5, s_ui_rle_5, s_ui_off_5 }};\n\n")

        # 6. Portraits
        for i, (cname, w, h, pal, rle, offs) in enumerate(portrait_data):
            assert max(offs) < 65536
            emit_u16(f"s_port_pal_{i}", pal)
            emit_u8(f"s_port_rle_{i}", rle)
            emit_u16(f"s_port_off_{i}", offs)
        f.write("const GsRleSprite gs_portraits[GS_NUM_PORTRAITS] = {\n")
        for i, (cname, w, h, _, _, _) in enumerate(portrait_data):
            f.write(f"    {{ {w}, {h}, s_port_pal_{i}, s_port_rle_{i}, s_port_off_{i} }},\n")
        f.write("};\n\n")

        # 7. Authentic Alpha UI Sprites
        amap = {}
        for i, (cname, w, h, pal, a32, rle, offs) in enumerate(alpha_ui_data):
            assert max(offs) < 65536
            emit_u16(f"s_aui_pal_{i}", pal)
            emit_u8(f"s_aui_a32_{i}", a32)
            emit_u8(f"s_aui_rle_{i}", rle)
            emit_u16(f"s_aui_off_{i}", offs)
            amap[cname] = (i, w, h)

        def aui_init(key):
            i, w, h = amap[key]
            return f"{{ {w}, {h}, s_aui_pal_{i}, s_aui_a32_{i}, s_aui_rle_{i}, s_aui_off_{i} }}"

        for arr_name, k0, k1 in [
            ("gs_ui_right_btn",  "right_btn_0",  "right_btn_1"),
            ("gs_ui_left_btn",   "left_btn_0",   "left_btn_1"),
            ("gs_ui_lone_btn",   "lone_btn_0",   "lone_btn_1"),
            ("gs_ui_level_card", "level_card_0", "level_card_1"),
            ("gs_ui_human_btn",  "human_btn_0",  "human_btn_1"),
            ("gs_ui_cpu_btn",    "cpu_btn_0",    "cpu_btn_1"),
            ("gs_ui_key_btn",    "key_btn_0",    "key_btn_1"),
        ]:
            f.write(f"const GsAlphaRleSprite {arr_name}[2] = {{\n")
            f.write(f"    {aui_init(k0)},\n")
            f.write(f"    {aui_init(k1)},\n")
            f.write("};\n")

        for sym, key in [
            ("gs_ui_generic_plate",    "generic_plate"),
            ("gs_ui_title_backdrop",   "title_backdrop"),
            ("gs_ui_dialog_left",      "dialog_left"),
            ("gs_ui_dialog_right",     "dialog_right"),
            ("gs_ui_level_inactive",   "level_inactive"),
            ("gs_ui_multi_num_bg",     "multi_num_bg"),
            ("gs_ui_num_btn",          "num_btn"),
            ("gs_ui_num_sel_btn",      "num_sel_btn"),
            ("gs_ui_player_tab",       "player_tab"),
            ("gs_ui_no_human",         "no_human"),
            ("gs_ui_no_key",           "no_key"),
            ("gs_ui_key_small",        "key_small"),
            ("gs_ui_play_against",     "play_against"),
            ("gs_ui_checkmark",        "checkmark"),
            ("gs_ui_left_arrow",       "left_arrow"),
            ("gs_ui_right_arrow",      "right_arrow"),
            ("gs_ui_char_glow",        "char_glow"),
            ("gs_ui_serius_logo",      "serius_logo"),
            ("gs_ui_rank_player_back", "rank_player_back"),
            ("gs_ui_rank_bar_left",    "rank_bar_left"),
            ("gs_ui_rank_bar_right",   "rank_bar_right"),
            ("gs_ui_rank_blue_sq",     "rank_blue_sq"),
            ("gs_ui_rank_up_arrow",    "rank_up_arrow"),
            ("gs_ui_rank_down_arrow",  "rank_down_arrow"),
        ]:
            f.write(f"const GsAlphaRleSprite {sym} = {aui_init(key)};\n")
        f.write("\n")

    return stats


def build_fonts():
    """Pre-rasterize crisp 1-bit proportional ASCII fonts from Verdana TTF."""
    font_specs = [
        ("TINY",   "verdanab.ttf", 8, 10,  90), # Multi-char keycaps, small captions, footer credit
        ("SMALL",  "verdanab.ttf", 9, 12, 105), # HUD, best time, orbs, rankings, credits
        ("MEDIUM", "verdanai.ttf", 13, 17, 100),# Menu buttons, dialogs, modals
        ("LARGE",  "verdanab.ttf", 14, 17, 110),# Number buttons, single-char keycaps, level titles
    ]
    all_glyph_bits = bytearray()
    font_tables = []

    for cname, ttf_name, px_size, line_h, thr in font_specs:
        font_path = os.path.join(FONT_DIR, ttf_name)
        if not os.path.exists(font_path):
            font_path = font_path[:-4] + ".woff"
        font = ImageFont.truetype(font_path, px_size)
        ascent, descent = font.getmetrics()
        glyphs = []
        for code in range(32, 127):
            ch = chr(code)
            adv = max(2, int(round(font.getlength(ch))))
            canvas = Image.new("L", (adv + 6, line_h + 4), 0)
            draw = ImageDraw.Draw(canvas)
            draw.text((1, 1), ch, fill=255, font=font)
            bbox = canvas.getbbox()
            if bbox is None:
                glyphs.append((0, 0, 0, 0, adv, 0))
            else:
                x0, y0, x1, y1 = bbox
                gw, gh = x1 - x0, y1 - y0
                off = len(all_glyph_bits)
                row_bytes = (gw + 7) // 8
                for yy in range(gh):
                    for bx in range(row_bytes):
                        byte = 0
                        for bit in range(8):
                            xx = bx * 8 + bit
                            if xx < gw and canvas.getpixel((x0 + xx, y0 + yy)) >= thr:
                                byte |= 1 << (7 - bit)
                        all_glyph_bits.append(byte)
                glyphs.append((x0 - 1, y0 - 1, gw, gh, adv, off))
        font_tables.append((cname, line_h, glyphs))

    h_path = os.path.join(OUT_DIR, "gs_font_data.h")
    with open(h_path, "w", encoding="utf-8") as f:
        f.write("""/* Auto-generated by tools/convert_assets.py: DO NOT EDIT BY HAND */
#ifndef GS_FONT_DATA_H
#define GS_FONT_DATA_H

#include <stdint.h>

typedef struct {
    int8_t   xoff;
    int8_t   yoff;
    uint8_t  w;
    uint8_t  h;
    uint8_t  adv;
    uint16_t bit_offset;
} GsGlyph;

typedef struct {
    uint8_t        line_height;
    const GsGlyph *glyphs; /* ASCII 32..126 (95 entries) */
} GsFont;

extern const uint8_t gs_font_bitmap[];
extern const GsFont  gs_font_tiny;
extern const GsFont  gs_font_small;
extern const GsFont  gs_font_medium;
extern const GsFont  gs_font_large;

#endif /* GS_FONT_DATA_H */
""")

    c_path = os.path.join(OUT_DIR, "gs_font_data.c")
    with open(c_path, "w", encoding="utf-8") as f:
        f.write('/* Auto-generated by tools/convert_assets.py: DO NOT EDIT BY HAND */\n')
        f.write('#include "gs_font_data.h"\n\n')
        f.write(f"const uint8_t gs_font_bitmap[{len(all_glyph_bits)}] = {{\n")
        for i in range(0, len(all_glyph_bits), 16):
            f.write("    " + ", ".join(f"0x{b:02X}u" for b in all_glyph_bits[i : i + 16]) + ",\n")
        f.write("};\n\n")
        for cname, line_h, glyphs in font_tables:
            low = cname.lower()
            f.write(f"static const GsGlyph s_glyphs_{low}[95] = {{\n")
            for xoff, yoff, gw, gh, adv, off in glyphs:
                f.write(f"    {{ {xoff}, {yoff}, {gw}, {gh}, {adv}, {off} }},\n")
            f.write("};\n")
            f.write(f"const GsFont gs_font_{low} = {{ {line_h}, s_glyphs_{low} }};\n\n")

    return len(all_glyph_bits) + len(font_tables) * 95 * 8


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    sprite_stats = build_sprites()
    font_bytes = build_fonts()
    sprite_stats["fonts_4sizes"] = font_bytes
    total = sum(sprite_stats.values())

    print("=== G-Switch 2 Visual Asset Conversion Report ===")
    for k, v in sprite_stats.items():
        print(f"  {k:18s}: {v:7d} B ({v / 1024.0:6.1f} KB)")
    print(f"  {'TOTAL ASSETS':18s}: {total:7d} B ({total / 1024.0:6.1f} KB)")


if __name__ == "__main__":
    main()
