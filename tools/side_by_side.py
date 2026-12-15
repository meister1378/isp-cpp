#!/usr/bin/env python3
"""Put several result images next to each other with captions (before/after, method A vs B).

  python3 side_by_side.py out.jpg a.ppm "caption A|note" b.ppm "caption B|note" [--crop x,y,w,h] [--width 800] [--cols 2]

A caption may carry more lines after '|' (e.g. a measured number, the applied stages).

Images may differ in channels (grey/colour). Needs OpenCV (python3-opencv).
"""
import argparse

import cv2
import numpy as np

from compare_stages import grid, label


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('pairs', nargs='+', help='image caption image caption ...')
    ap.add_argument('--crop')
    ap.add_argument('--width', type=int, default=800)
    ap.add_argument('--cols', type=int, default=0, help='default: all in one row')
    a = ap.parse_args()
    if len(a.pairs) % 2:
        raise SystemExit('give image/caption pairs')
    tiles = []
    for path, cap in zip(a.pairs[::2], a.pairs[1::2]):
        img = cv2.imread(path, cv2.IMREAD_UNCHANGED)
        if img is None:
            raise SystemExit(f'cannot read {path}')
        if a.crop:
            x, y, w, h = map(int, a.crop.split(','))
            img = cv2.resize(img[y:y + h, x:x + w], (a.width, int(h * a.width / w)), interpolation=cv2.INTER_NEAREST)
        else:
            img = cv2.resize(img, (a.width, int(img.shape[0] * a.width / img.shape[1])), interpolation=cv2.INTER_AREA)
        tiles.append(label(img, cap))
    cv2.imwrite(a.out, grid(tiles, a.cols or len(tiles)), [cv2.IMWRITE_JPEG_QUALITY, 88])
    print(f'{len(tiles)} images -> {a.out}')


if __name__ == '__main__':
    main()
