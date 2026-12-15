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


def label(img, text):
    """Caption bar on top of a tile. 'Title|note' draws the note as a second, yellow line
    (e.g. a measured number). Text size follows the tile width so it stays readable."""
    img = img if img.ndim == 3 else cv2.cvtColor(img, cv2.COLOR_GRAY2BGR)
    title, _, note = text.partition('|')
    s = img.shape[1] / 600                       # 600 px wide tile -> font scale 1
    line = int(44 * s)
    bar = np.zeros((line * (2 if note else 1) + int(10 * s), img.shape[1], 3), np.uint8)
    cv2.putText(bar, title, (int(14 * s), int(34 * s)), cv2.FONT_HERSHEY_DUPLEX, 1.05 * s, (255, 255, 255),
                max(1, int(2 * s)), cv2.LINE_AA)
    if note:
        cv2.putText(bar, note, (int(14 * s), int(34 * s) + line), cv2.FONT_HERSHEY_DUPLEX, 0.95 * s, (60, 220, 255),
                    max(1, int(2 * s)), cv2.LINE_AA)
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
