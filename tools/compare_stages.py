#!/usr/bin/env python3
"""Make one labelled comparison sheet from the stage images written by `isp_run --dump-stages DIR`.

  python3 compare_stages.py DIR out.jpg [--crop x,y,w,h] [--zoom 2] [--cols 4] [--only a,b,c]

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
    img = img if img.ndim == 3 else cv2.cvtColor(img, cv2.COLOR_GRAY2BGR)
    img = img.copy()
    s = max(0.5, img.shape[1] / 900)
    cv2.rectangle(img, (0, 0), (img.shape[1], int(36 * s)), (0, 0, 0), -1)
    cv2.putText(img, text, (int(8 * s), int(25 * s)), cv2.FONT_HERSHEY_SIMPLEX, 0.75 * s, (255, 255, 255), max(1, int(2 * s)))
    return img


def grid(tiles, cols, gap=4):
    h, w = tiles[0].shape[:2]
    rows = [tiles[i:i + cols] for i in range(0, len(tiles), cols)]
    blank = np.full((h, w, 3), 40, np.uint8)
    out = []
    for r in rows:
        r = r + [blank] * (cols - len(r))
        out.append(np.hstack([np.pad(t, ((0, gap), (0, gap), (0, 0)), constant_values=40) for t in r]))
    return np.vstack(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('dir')
    ap.add_argument('out')
    ap.add_argument('--crop', help='x,y,w,h in the full image')
    ap.add_argument('--zoom', type=float, default=1.0)
    ap.add_argument('--width', type=int, default=640, help='tile width when not cropping')
    ap.add_argument('--cols', type=int, default=4)
    ap.add_argument('--only', help='comma-separated stage names to keep')
    a = ap.parse_args()

    files = sorted(glob.glob(os.path.join(a.dir, '[0-9][0-9]_*.p[gp]m')))
    keep = set(a.only.split(',')) if a.only else None
    tiles = []
    for f in files:
        stem = re.sub(r'^\d\d_', '', os.path.splitext(os.path.basename(f))[0])
        if keep and stem not in keep:
            continue
        img = cv2.imread(f, cv2.IMREAD_UNCHANGED)
        if a.crop:
            x, y, w, h = map(int, a.crop.split(','))
            img = img[y:y + h, x:x + w]
            img = cv2.resize(img, (int(w * a.zoom), int(h * a.zoom)), interpolation=cv2.INTER_NEAREST)
        else:
            img = cv2.resize(img, (a.width, int(img.shape[0] * a.width / img.shape[1])), interpolation=cv2.INTER_AREA)
        tiles.append(label(img, LABELS.get(stem, stem)))
    cv2.imwrite(a.out, grid(tiles, a.cols), [cv2.IMWRITE_JPEG_QUALITY, 88])
    print(f'{len(tiles)} stages -> {a.out}')


if __name__ == '__main__':
    main()
