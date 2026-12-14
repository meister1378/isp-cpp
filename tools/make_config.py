#!/usr/bin/env python3
"""Make an isp_run config from a Raspberry Pi capture (frame .json metadata) and the libcamera
tuning file (e.g. /usr/share/libcamera/ipa/rpi/vc4/imx219.json).

  python3 make_config.py frame.json imx219.json > camera.cfg

Takes: size/stride/Bayer order and white-balance gains / colour matrix from the frame metadata,
black level from the metadata, lens-shading tables and tone curve from the tuning file.
Standard library only.
"""
import json
import sys


def interp_ct(cals, ct):
    """Linear interpolation of a per-colour-temperature table."""
    cals = sorted(cals, key=lambda c: c['ct'])
    if ct <= cals[0]['ct']:
        return cals[0]['table']
    if ct >= cals[-1]['ct']:
        return cals[-1]['table']
    for a, b in zip(cals, cals[1:]):
        if a['ct'] <= ct <= b['ct']:
            f = (ct - a['ct']) / (b['ct'] - a['ct'])
            return [x * (1 - f) + y * f for x, y in zip(a['table'], b['table'])]


def centre_normalise(t, w=16, h=12):
    """The Pi tables also carry an overall colour ratio that the AWB gains already set: keep only
    the spatial part by making the centre of the grid 1.0."""
    c = [t[y * w + x] for y in (h // 2 - 1, h // 2) for x in (w // 2 - 1, w // 2)]
    m = sum(c) / len(c)
    return [v / m for v in t]


def main():
    meta = json.load(open(sys.argv[1]))
    tun = {k: v for a in json.load(open(sys.argv[2]))['algorithms'] for k, v in a.items()}
    al = tun['rpi.alsc']
    ct = meta.get('ColourTemperature', 5000)
    lum = [1 + (v - 1) * al.get('luminance_strength', 1.0) for v in al['luminance_lut']]
    cr = interp_ct(al['calibrations_Cr'], ct)
    cb = interp_ct(al['calibrations_Cb'], ct)
    lum, cr, cb = centre_normalise(lum), centre_normalise(cr), centre_normalise(cb)
    curve = [v / 65535 for v in tun['rpi.contrast']['gamma_curve']]
    f = lambda v: ' '.join(f'{x:.5g}' for x in v)
    black = (meta.get('SensorBlackLevels') or [tun['rpi.black_level']['black_level']])[0] / 64
    r, b = meta['ColourGains']
    lines = [
        f'# generated from {sys.argv[1]} (colour temperature {ct} K)',
        'raw.format = raw10', f'raw.width = {meta["w"]}', f'raw.height = {meta["h"]}', f'raw.stride = {meta["stride"]}',
        f'bayer = {meta["bayer_order"]}', f'black = {black:g}', 'white = 1023',
        'dpc.threshold = 0.08',
        'lsc.grid = 16 12', f'lsc.r = {f([l * c for l, c in zip(lum, cr)])}', f'lsc.g = {f(lum)}',
        f'lsc.b = {f([l * c for l, c in zip(lum, cb)])}',
        'wb.mode = fixed', f'wb.gains = {r:.4f} 1 {b:.4f}',
        'demosaic = mhc',
        f'ccm = {f(meta["ColourCorrectionMatrix"])}',
        'tone = curve', f'tone.curve = {f(curve)}',
        'nr2d = 0', 'sharpen = 0', 'contrast = 0',
        'nr3d.alpha = 0.25', 'nr3d.threshold = 0.008',
    ]
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
