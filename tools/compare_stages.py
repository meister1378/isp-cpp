#!/usr/bin/env python3
"""Make one labelled comparison sheet from the stage images written by `isp_run --dump-stages DIR`.

  python3 compare_stages.py DIR out.jpg [--crop x,y,w,h] [--width 800] [--cols 2]
                            [--only raw_input,demosaic,...] [--captions "1. RAW;2. demosaic;..."]

Each tile is one stage (in processing order), the same crop for every stage, so the effect of each
step is visible side by side. Needs OpenCV (python3-opencv).
"""
import argparse
import glob
import os
import re

import cv2
import numpy as np

LABELS = {  # file stem -> caption
    'raw_input': 'RAW input (sensor values)', 'black_level': '+ black level', 'row_noise': '+ row-noise (FPN) fix',
    'defect_pixel': '+ defect pixels', 'lens_shading': '+ lens shading', 'white_balance': '+ white balance',
    'demosaic': '+ demosaic', 'color_matrix': '+ colour matrix', 'temporal_nr': '+ 3D NR (temporal)',
    'noise_2d': '+ 2D NR', 'tone': '+ tone curve', 'tone_hdr': '+ HDR tone map', 'sharpen': '+ sharpen',
    'contrast': '+ contrast', 'distortion': '+ lens distortion fix',
}


# Korean-capable fonts tried in order (ISP_FONT overrides). Without one, captions fall back to
# OpenCV's built-in font, which only draws ASCII.
FONTS = [os.environ.get('ISP_FONT', ''), '/usr/share/fonts/truetype/nanum/NanumSquareB.ttf',
         '/usr/share/fonts/truetype/nanum/NanumGothicBold.ttf', '/usr/share/fonts/truetype/nanum/NanumGothic.ttf',
         '/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc', '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc']


def _font(size):
    try:
        from PIL import ImageFont
    except ImportError:
        return None
    for path in FONTS:
        if path and os.path.exists(path):
            return ImageFont.truetype(path, size)
    return None


def label(img, text):
    """Caption bar on top of a tile: 'Title|note' -> a large white title and a yellow note line
    (e.g. the measured result). Text size follows the tile width."""
    img = img if img.ndim == 3 else cv2.cvtColor(img, cv2.COLOR_GRAY2BGR)
    title, _, note = text.partition('|')
    w = img.shape[1]
    big, small = int(w * 0.055), int(w * 0.042)
    pad = int(w * 0.025)
    bar_h = pad * 2 + big + (small + pad // 2 if note else 0)
    bar = np.full((bar_h, w, 3), 20, np.uint8)
    f_big, f_small = _font(big), _font(small)
    if f_big:
        from PIL import Image, ImageDraw
        pil = Image.fromarray(bar)
        d = ImageDraw.Draw(pil)

        def fit(text, size):                     # shrink the font until the line fits the tile
            f = _font(size)
            while size > 10 and d.textsize(text, font=f)[0] > w - 2 * pad:
                size -= 1
                f = _font(size)
            return f
        f_big, f_small = fit(title, big), fit(note, small) if note else f_small
        d.text((pad, pad - big // 10), title, font=f_big, fill=(255, 255, 255))
        if note:
            d.text((pad, pad + big + pad // 3), note, font=f_small, fill=(255, 205, 60))
        bar = np.array(pil)[:, :, ::-1].copy()      # PIL is RGB, OpenCV is BGR
    else:
        s = w / 600
        cv2.putText(bar, title, (pad, pad + big), cv2.FONT_HERSHEY_DUPLEX, 1.05 * s, (255, 255, 255), max(1, int(2 * s)), cv2.LINE_AA)
        if note:
            cv2.putText(bar, note, (pad, bar_h - pad), cv2.FONT_HERSHEY_DUPLEX, 0.9 * s, (60, 205, 255), max(1, int(2 * s)), cv2.LINE_AA)
    return np.vstack([bar, img])


def grid(tiles, cols, gap=8):
    h, w = max(t.shape[0] for t in tiles), tiles[0].shape[1]
    tiles = [np.pad(t, ((0, h - t.shape[0]), (0, 0), (0, 0)), constant_values=255) for t in tiles]
    rows = [tiles[i:i + cols] for i in range(0, len(tiles), cols)]
    blank = np.full((h, w, 3), 255, np.uint8)
    out = []
    for r in rows:
        r = r + [blank] * (cols - len(r))
        out.append(np.hstack([np.pad(t, ((0, gap), (0, gap), (0, 0)), constant_values=255) for t in r]))
    return np.vstack(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('dir')
    ap.add_argument('out')
    ap.add_argument('--crop', help='x,y,w,h in the full image')
    ap.add_argument('--width', type=int, default=800, help='tile width (a crop is scaled to it)')
    ap.add_argument('--cols', type=int, default=2)
    ap.add_argument('--only', help='comma-separated stage names to keep')
    ap.add_argument('--captions', help="';'-separated captions replacing the stage names (same order as --only)")
    a = ap.parse_args()

    files = sorted(glob.glob(os.path.join(a.dir, '[0-9][0-9]_*.p[gp]m')))
    keep = a.only.split(',') if a.only else None
    captions = dict(zip(keep, a.captions.split(';'))) if keep and a.captions else {}
    tiles = []
    for f in files:
        stem = re.sub(r'^\d\d_', '', os.path.splitext(os.path.basename(f))[0])
        if keep and stem not in keep:
            continue
        img = cv2.imread(f, cv2.IMREAD_UNCHANGED)
        if a.crop:
            x, y, w, h = map(int, a.crop.split(','))
            img = cv2.resize(img[y:y + h, x:x + w], (a.width, int(h * a.width / w)), interpolation=cv2.INTER_NEAREST)
        else:
            img = cv2.resize(img, (a.width, int(img.shape[0] * a.width / img.shape[1])), interpolation=cv2.INTER_AREA)
        tiles.append(label(img, captions.get(stem, LABELS.get(stem, stem))))
    cv2.imwrite(a.out, grid(tiles, a.cols), [cv2.IMWRITE_JPEG_QUALITY, 88])
    print(f'{len(tiles)} stages -> {a.out}')


if __name__ == '__main__':
    main()
