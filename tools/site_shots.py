# SPDX-License-Identifier: GPL-3.0-only
"""The site's HOME screenshots: tests/stattic_site_shots.c's 240x240 frames, doubled (nearest) to PNG.
Usage: site_shots.py FRAMES_DIR OUT_DIR"""
import sys
from pathlib import Path
from PIL import Image

src, out = Path(sys.argv[1]), Path(sys.argv[2])
for p in sorted(src.glob('home*.ppm')):
    Image.open(p).convert('RGB').resize((480, 480), Image.NEAREST).save(out / (p.stem + '.png'), optimize=True)
    print(out / (p.stem + '.png'))
