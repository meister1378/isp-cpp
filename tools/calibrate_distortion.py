#!/usr/bin/env python3
"""Lens distortion calibration from checkerboard photos -> the `distortion = ...` config line.

  python3 calibrate_distortion.py --cols 9 --rows 6 img1.png img2.png ...   (or .npy RGB/grey arrays)

--cols/--rows count the *inner* corners of the board. Take 10-20 photos with the board in different
positions and tilts, filling the corners of the frame too. Needs OpenCV (python3-opencv).
Prints the RMS reprojection error and the line to paste into the isp_run config:
  distortion = fx fy cx cy k1 k2 k3 p1 p2
"""
import argparse
import sys

import cv2
import numpy as np


def load_grey(path):
    img = np.load(path) if path.endswith('.npy') else cv2.imread(path, cv2.IMREAD_UNCHANGED)
    if img is None:
        raise SystemExit(f'cannot read {path}')
    return cv2.cvtColor(img, cv2.COLOR_BGR2GRAY) if img.ndim == 3 else img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--cols', type=int, required=True, help='inner corners per row')
    ap.add_argument('--rows', type=int, required=True, help='inner corners per column')
    ap.add_argument('--show', help='write a picture of the detected corners of the first image here')
    ap.add_argument('images', nargs='+')
    a = ap.parse_args()

    pattern = (a.cols, a.rows)
    board = np.zeros((a.cols * a.rows, 3), np.float32)
    board[:, :2] = np.mgrid[0:a.cols, 0:a.rows].T.reshape(-1, 2)     # board units: one square = 1
    obj, img_pts, size = [], [], None
    crit = (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 30, 1e-3)
    for path in a.images:
        g = load_grey(path)
        size = g.shape[::-1]
        ok, corners = cv2.findChessboardCorners(g, pattern, cv2.CALIB_CB_ADAPTIVE_THRESH | cv2.CALIB_CB_NORMALIZE_IMAGE)
        print(f'{path}: {"found" if ok else "no board"}', file=sys.stderr)
        if not ok:
            continue
        corners = cv2.cornerSubPix(g, corners, (11, 11), (-1, -1), crit)
        obj.append(board)
        img_pts.append(corners)
        if a.show and len(obj) == 1:
            vis = cv2.drawChessboardCorners(cv2.cvtColor(g, cv2.COLOR_GRAY2BGR), pattern, corners, True)
            cv2.imwrite(a.show, vis)
    if len(obj) < 5:
        raise SystemExit(f'only {len(obj)} usable images; need at least 5 (10-20 recommended)')
    rms, K, dist, _, _ = cv2.calibrateCamera(obj, img_pts, size, None, None)
    k1, k2, p1, p2, k3 = dist.ravel()[:5]
    print(f'# {len(obj)} images, RMS reprojection error {rms:.3f} px (good: < 0.5)')
    print(f'distortion = {K[0, 0]:.3f} {K[1, 1]:.3f} {K[0, 2]:.3f} {K[1, 2]:.3f} '
          f'{k1:.6f} {k2:.6f} {k3:.6f} {p1:.6f} {p2:.6f}')


if __name__ == '__main__':
    main()
