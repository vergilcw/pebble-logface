#!/usr/bin/env python3
"""Reads the digits of Pebble's built-in Bitham fonts off the emulator, for the settings page's
preview (ADR 0006). Bundled fonts are rendered from their files (scripts/numeral_fonts.py glyphs),
but Bitham lives in the watch firmware, so this takes one emulator screenshot per Bitham font
(Light theme, Pebble Time 2; the firmware draws them the same on Pebble Round 2), finds each
digit where the face's own layout puts it, and keeps its pixels.

Writes src/preview/system_glyphs.json: {font key: [ten base64 bitmaps, packed as in
numeral_fonts.glyph_bits]}. Run with the pebble-tool venv's Python (it has Pillow) after
scripts/build_preview.sh has built build/preview/; then run scripts/build_preview.sh again.
"""
import base64
import json
import os
import subprocess
import sys
import tempfile

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

DIGIT_OPS = r"""
const P = require('./src/preview/preview.js'), S = require('./src/pkjs/settings.js'), fs = require('fs');
P.load(fs.readFileSync('build/preview/face.wasm'), JSON.parse(fs.readFileSync('build/preview/glyphs.json')))
  .then(p => {
    const list = p.displayList(S.encode({font: +process.argv[1], themeMode: 'light'}),
                               {platform: 'emery', theme: 'light', hour: 10, minute: 9});
    console.log(JSON.stringify(list.ops.filter(o => o.kind === 5).map(o => [o.value, o.points[0]])));
  });
"""


def main():
    with open(os.path.join(ROOT, "build", "preview", "glyphs.json")) as f:
        fonts = json.load(f)["fonts"]
    out = {}
    for index, font in enumerate(fonts):
        if not font["key"].startswith("SYS_"):
            continue
        metrics = font["rect"]
        with tempfile.TemporaryDirectory() as tmp:
            env = dict(os.environ, LF_FONT=str(index), LF_THEME="1", PLATFORMS="emery")
            subprocess.run([os.path.join(ROOT, "scripts", "preview.sh"), tmp, "10:09:30"], cwd=ROOT, env=env,
                           check=True, stdout=subprocess.DEVNULL)
            shot = Image.open(os.path.join(tmp, "emery.png")).convert("L")
        ops = json.loads(subprocess.run(["node", "-e", DIGIT_OPS, str(index)], cwd=ROOT, check=True,
                                        capture_output=True, text=True).stdout)
        bitmaps = {}
        for digit, (x, y) in ops:
            if digit in bitmaps:
                continue
            m = metrics[digit]
            x0, y0 = x + m["left"], y + m["top"]
            bits = [1 if shot.getpixel((x0 + i, y0 + j)) < 128 else 0
                    for j in range(m["height"]) for i in range(m["width"])]
            # The digit's ink must lie inside its measured box: nothing dark just outside it.
            ring = [(x0 + i, y0 - 1) for i in range(m["width"])] + [(x0 + i, y0 + m["height"]) for i in range(m["width"])] \
                + [(x0 - 1, y0 + j) for j in range(m["height"])] + [(x0 + m["width"], y0 + j) for j in range(m["height"])]
            if any(shot.getpixel(p) < 128 for p in ring):
                sys.exit(f'{font["key"]}: ink outside the box of digit {digit}')
            packed = bytes(sum(b << (7 - k) for k, b in enumerate(bits[i:i + 8])) for i in range(0, len(bits), 8))
            bitmaps[digit] = base64.b64encode(packed).decode()
        if sorted(bitmaps) != list(range(10)):
            sys.exit(f'{font["key"]}: not every digit was found')
        out[font["key"]] = [bitmaps[d] for d in range(10)]
        print(font["key"], "captured")
    with open(os.path.join(ROOT, "src", "preview", "system_glyphs.json"), "w") as f:
        json.dump(out, f, indent=1)
        f.write("\n")


if __name__ == "__main__":
    main()
