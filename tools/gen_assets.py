#!/usr/bin/env python3
"""Generates src/assets.c / src/assets.h (font atlas + Japanese subtitle bitmaps),
voice/vNN.wav (Japanese TTS callouts), ICON0.PNG and PIC1.PNG."""
import os, sys, wave, math, random
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'src')
OFL = '/usr/share/fonts/truetype/google-fonts/ofl'
F_UI = OFL + '/firasans/FiraSans-Bold.ttf'
F_BIG = OFL + '/anton/Anton-Regular.ttf'
F_JP = '/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc'

# unit order + key order must match game.c (KEY_START..KEY_SUB)
KEYS = ['start', 'sp', 'ult', 'hit', 'win', 'awk', 'sub']
UNITS = [
 ('flame', 2.0, ['勝負だ!', '燃え上がれ!', '奥義、日輪旋風!', 'くっ!', '俺の勝ちだ!', 'まだ終わらない!', '甘い!']),
 ('hex', -3.0, ['来いよ。', '吸い込め!', '領域、展開!', 'ちっ!', '相手が悪かったな。', '本気を出すか。', '遅い!']),
 ('frost', 0.0, ['行くぞ。', '凍りつけ!', '全開だ、炎と氷!', 'ぐっ!', '当然の結果だ。', '限界を超える!', '見えてる!']),
 ('azure', 1.0, ['燃やしてやる!', '青い炎だ!', '全部、燃え尽きろ!', 'いてっ!', 'どうだ!', '炎よ、解き放て!', 'こっちだ!']),
 ('royal', 3.0, ['楽しもうぜ。', '跳ね返す!', '王の一撃!', 'おっと!', '楽しかったぜ。', '魔力全開!', '残念!']),
 ('brawl', -4.0, ['かかってこい!', 'どけぇ!', '絶対に、倒れない!', '効かねぇ!', '仲間のおかげだ。', 'ここからが本番だ!', '読めてるぜ!']),
]

def c_bytes(name, data):
    out = [f'const unsigned char {name}[{len(data)}] = {{']
    for i in range(0, len(data), 32):
        out.append(','.join(str(b) for b in data[i:i+32]) + ',')
    out.append('};')
    return '\n'.join(out)

def build_fonts():
    specs = [(F_UI, 11), (F_BIG, 18), (F_BIG, 40)]
    AW = 512
    glyphs = []  # per font: list of (img, ox, oy, adv)
    metrics = []
    for path, size in specs:
        f = ImageFont.truetype(path, size)
        asc, desc = f.getmetrics()
        gl = []
        for ch in range(32, 127):
            c = chr(ch)
            bbox = f.getbbox(c)
            adv = int(round(f.getlength(c)))
            if bbox[2] <= bbox[0]:
                gl.append((None, 0, 0, adv)); continue
            w, h = bbox[2]-bbox[0], bbox[3]-bbox[1]
            im = Image.new('L', (w, h), 0)
            ImageDraw.Draw(im).text((-bbox[0], -bbox[1]), c, font=f, fill=255)
            gl.append((im, bbox[0], bbox[1], adv))
        glyphs.append(gl); metrics.append((asc + desc, asc))
    # shelf pack
    x = y = rowh = 0
    pos = []
    for gl in glyphs:
        pl = []
        for im, ox, oy, adv in gl:
            if im is None:
                pl.append((0, 0, 0, 0)); continue
            if x + im.width + 1 > AW:
                x = 0; y += rowh + 1; rowh = 0
            pl.append((x, y, im.width, im.height))
            x += im.width + 1; rowh = max(rowh, im.height)
        pos.append(pl)
    AH = 1
    while AH < y + rowh + 1: AH *= 2
    atlas = Image.new('L', (AW, AH), 0)
    for gl, pl in zip(glyphs, pos):
        for (im, *_), (px, py, w, h) in zip(gl, pl):
            if im is not None: atlas.paste(im, (px, py))
    tab = []
    for fi, (gl, pl) in enumerate(zip(glyphs, pos)):
        rows = []
        for (im, ox, oy, adv), (px, py, w, h) in zip(gl, pl):
            rows.append(f'{{{px},{py},{w},{h},{ox},{oy},{adv}}}')
        tab.append(f'{{{metrics[fi][0]},{{' + ','.join(rows) + '}}')
    return atlas, AW, AH, tab

def build_jp():
    f = ImageFont.truetype(F_JP, 16, index=0)
    ims = []
    for _, _, lines in UNITS:
        for t in lines:
            txt = '「' + t + '」'
            bbox = f.getbbox(txt)
            w, h = bbox[2] - bbox[0] + 2, bbox[3] - bbox[1] + 2
            im = Image.new('L', (w, h), 0)
            ImageDraw.Draw(im).text((1 - bbox[0], 1 - bbox[1]), txt, font=f, fill=255)
            ims.append(im)
    return ims

def build_voices():
    try:
        import pyopenjtalk
    except ImportError:
        print('pyopenjtalk missing: voices skipped'); return
    vd = os.path.join(ROOT, 'voice'); os.makedirs(vd, exist_ok=True)
    n = 0
    for ui, (_, tone, lines) in enumerate(UNITS):
        for ki, t in enumerate(lines):
            x, sr = pyopenjtalk.tts(t, half_tone=tone, speed=1.05)
            x = np.asarray(x, dtype=np.float64)
            # resample to 22050 Hz
            n_out = int(len(x) * 22050 / sr)
            xs = np.interp(np.linspace(0, len(x) - 1, n_out), np.arange(len(x)), x)
            peak = max(1.0, np.abs(xs).max())
            xs = xs / peak * 26000
            y = xs.astype(np.int16)
            with wave.open(os.path.join(vd, f'v{ui*7+ki:02d}.wav'), 'wb') as w:
                w.setnchannels(1); w.setsampwidth(2); w.setframerate(22050); w.writeframes(y.tobytes())
            n += 1
    print('voices', n)

def draw_fig(d, x, y, s, col, col2, flip=1, pose=0):
    ink = (11, 12, 16); body = (44, 49, 64)
    def P(px, py): return (x + px * s * flip, y + py * s)
    def L(a, b, w, c):
        d.line([P(*a), P(*b)], fill=ink, width=int(w * s + 4)); d.line([P(*a), P(*b)], fill=c, width=int(w * s))
    L((-.05, -.95), (-.25, -.05), .17, (32, 36, 47))
    L((.05, -.95), (.3, -.5), .18, (38, 43, 55)); L((.3, -.5), (.35, -.02), .16, (38, 43, 55))
    d.polygon([P(-.26, -1.5), P(.26, -1.5), P(.2, -.9), P(-.2, -.9)], fill=ink)
    d.polygon([P(-.22, -1.46), P(.22, -1.46), P(.17, -.94), P(-.17, -.94)], fill=body)
    d.rectangle([P(-.18, -1.0), P(.18, -.92)] if flip > 0 else [P(.18, -1.0), P(-.18, -.92)], fill=col)
    hx, hy = P(.02, -1.67); r = .2 * s
    d.ellipse([hx - r, hy - r, hx + r, hy + r], fill=ink); r2 = .16 * s
    d.ellipse([hx - r2, hy - r2, hx + r2, hy + r2], fill=(232, 226, 214))
    d.rectangle([hx - r2, hy - .1 * s, hx + r2, hy - .04 * s], fill=col)
    if pose:
        L((.1, -1.4), (.55, -1.75), .13, body); L((.55, -1.75), (1.35, -2.4), .05, col2)
    else:
        L((.1, -1.4), (.3, -1.1), .13, body); L((.3, -1.1), (.5, -1.2), .12, body)

def hexc(h): return tuple(int(h[i:i+2], 16) for i in (1, 3, 5))

def build_images():
    cols = ['#ff6b2c', '#9b5cff', '#4fd2ff', '#2f6bff', '#ffc23a', '#ff3b5c']
    col2 = ['#ffd23f', '#e2c6ff', '#ff5a5a', '#8fd0ff', '#fff3c4', '#f4f4f4']
    for name, (W, H), big in (('ICON0.PNG', (144, 80), 26), ('PIC1.PNG', (480, 272), 0)):
        im = Image.new('RGB', (W, H), (17, 19, 24)); d = ImageDraw.Draw(im)
        for i in range(H):
            t = i / H
            d.line([(0, i), (W, i)], fill=(int(255 * (1 - t) + 60 * t), int(120 * (1 - t) + 30 * t), int(60 * (1 - t) + 70 * t)))
        if name == 'PIC1.PNG':
            d.polygon([(0, 190), (480, 170), (480, 272), (0, 272)], fill=(201, 184, 154))
            for i in range(6):
                draw_fig(d, 60 + i * 72, 240, 55, hexc(cols[i]), hexc(col2[i]), 1 if i < 3 else -1, i % 2)
            f = ImageFont.truetype(F_BIG, 44)
            for dx, dy, c in ((3, 3, (0, 0, 0)), (0, 0, (255, 255, 255))):
                d.text((24 + dx, 18 + dy), 'ANIME CROSSOVER ARENA', font=f, fill=c)
        else:
            draw_fig(d, 30, 74, 34, hexc(cols[0]), hexc(col2[0]), 1, 1)
            draw_fig(d, 114, 74, 34, hexc(cols[3]), hexc(col2[3]), -1, 1)
            f = ImageFont.truetype(F_BIG, big)
            for dx, dy, c in ((2, 2, (0, 0, 0)), (0, 0, (255, 255, 255))):
                d.text((44 + dx, 4 + dy), 'ACA', font=f, fill=c)
            f2 = ImageFont.truetype(F_UI, 11)
            d.text((40, 38), 'CROSSOVER', font=f2, fill=(255, 210, 63))
            d.text((44, 50), 'ARENA', font=f2, fill=(255, 210, 63))
        im.save(os.path.join(ROOT, name))

def main():
    atlas, AW, AH, tab = build_fonts()
    jps = build_jp()
    h = ['#ifndef ASSETS_H', '#define ASSETS_H',
         'typedef struct { short x, y, w, h, ox, oy, adv; } Glyph;',
         'typedef struct { short lineh; Glyph g[95]; } FontDef;',
         'typedef struct { short w, h; const unsigned char *px; } Bitmap;',
         f'#define FONT_ATLAS_W {AW}', f'#define FONT_ATLAS_H {AH}', f'#define JP_LINES {len(jps)}',
         f'extern const unsigned char font_atlas[{AW*AH}];', 'extern const FontDef fonts[3];',
         'extern const Bitmap jp_lines[JP_LINES];', '#endif']
    open(os.path.join(SRC, 'assets.h'), 'w').write('\n'.join(h) + '\n')
    c = ['#include "assets.h"', c_bytes('font_atlas', atlas.tobytes())]
    c.append('const FontDef fonts[3] = {' + ',\n'.join(tab) + '};')
    for i, im in enumerate(jps):
        c.append(c_bytes(f'jp{i}', im.tobytes()))
    c.append('const Bitmap jp_lines[JP_LINES] = {' + ','.join(f'{{{im.width},{im.height},jp{i}}}' for i, im in enumerate(jps)) + '};')
    open(os.path.join(SRC, 'assets.c'), 'w').write('\n'.join(c) + '\n')
    print('atlas', AW, AH, 'jp', len(jps), 'maxw', max(i.width for i in jps))
    build_images()
    if '--no-voice' not in sys.argv:
        build_voices()

main()
