#!/usr/bin/env python3
"""Palette-extraction reproducibility check (CTest).

Re-runs tools/pal_extract/extract_pals.py (which recovers the compile-time
palettes from the original OMF OBJs) and compares its output byte-for-byte
with the committed RGB6 payloads used by Demo scenes.

Exits 0 on full match. Returns 77 when the optional archival OMF inputs are
not present; CTest maps that code to an explicit skipped test.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
SCRIPT = os.path.join(HERE, '..', 'pal_extract', 'extract_pals.py')
PALETTE_DIR = os.path.join(ROOT, 'port', 'demo', 'voodka', 'content', 'palettes')
PALS = (
    ('jup.pal', 'tunnel_landscape.rgb6'),
    ('tn.pal', 'tunnel_background.rgb6'),
    ('sw.pal', 'processor_surface.rgb6'),
    ('p8_sw.pal', 'red_lamp.rgb6'),
    ('metal.pal', 'shared_metal.rgb6'),
    ('proc.pal', 'processor_object.rgb6'),
)
REFERENCE = os.path.join(ROOT, 'reference', 'source',
                         'demoscene-absence-voodka-master')
REQUIRED_OBJS = (
    os.path.join(REFERENCE, 'CODE', 'P3', 'P3.OBJ'),
    os.path.join(REFERENCE, 'CODE', 'P4', 'P4.OBJ'),
    os.path.join(REFERENCE, 'CODE', 'P8', 'P8.OBJ'),
)


def main():
    if len(sys.argv) != 2:
        print('usage: pal_repro_check.py <build-output-directory>')
        return 2
    out_dir = os.path.abspath(sys.argv[1])

    missing = [p for p in REQUIRED_OBJS if not os.path.isfile(p)]
    if missing:
        print('SKIP pal.repro: archival OMF inputs are not present in this checkout')
        for p in missing:
            print('  missing:', os.path.relpath(p, ROOT))
        print('Provide the original CODE/P*.OBJ files on a provenance-enabled')
        print('validation host to run the byte-for-byte extraction check.')
        return 77

    r = subprocess.run([sys.executable, SCRIPT,
                        '--source-root', REFERENCE,
                        '--output-dir', out_dir],
        capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout)
        print(r.stderr)
        print('extract_pals.py failed')
        return 1
    bad = 0
    for extracted, runtime in PALS:
        a = open(os.path.join(out_dir, extracted), 'rb').read()
        b = open(os.path.join(PALETTE_DIR, runtime), 'rb').read()
        if a != b:
            print('MISMATCH', extracted, '->', runtime)
            bad += 1
        else:
            print('  %-12s %3d bytes identical' % (extracted, len(a)))
    if bad:
        print('pal.repro: %d mismatches' % bad)
        return 1
    print('pal.repro: OK (extraction reproducible from the original OBJs)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
