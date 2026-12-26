#!/usr/bin/env bash
# Builds the settings page with its live preview (ADR 0006):
#   1. the face's C core (src/c/core) as WebAssembly, with src/preview/face_wasm.c;
#   2. every numeral font's digit bitmaps (scripts/numeral_fonts.py glyphs);
#   3. src/config/index.html, the single bundled page: src/config/page.html with the settings
#      encoder, the preview renderer, the WebAssembly and the glyphs inlined
#      (scripts/build_config_page.js).
# Needs clang with the wasm32 target and wasm-ld, Python with freetype-py (pebble-tool's venv
# has it: PYTHON=/path/to/venv/bin/python), and Node. `make test` checks that the committed page
# is up to date with its sources.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/preview

exports=""
for f in lf_preview_settings_buffer lf_preview_settings_size lf_preview_digits_buffer \
         lf_preview_glyph_size lf_preview_compose lf_preview_text lf_preview_set_text_size \
         lf_preview_text_medium lf_preview_icon_size lf_preview_icon_pixel lf_preview_draw lf_preview_shade lf_preview_ops lf_preview_points lf_preview_op_size; do
  exports="$exports -Wl,--export=$f"
done
core="src/c/core/face.c src/c/core/complications.c src/c/core/icons.c src/c/core/readings.c src/c/core/hands.c src/c/core/dial_layout.c src/c/core/numeral_layout.c
      src/c/core/settings.c src/c/core/theme.c src/c/core/clock_math.c"
# shellcheck disable=SC2086
"${CLANG:-clang}" --target=wasm32 -std=c99 -O2 -nostdlib -Wall -Wextra -Werror \
  -Wl,--no-entry $exports -Wl,--allow-undefined -Wl,--strip-all \
  -o build/preview/face.wasm src/preview/face_wasm.c $core

"${PYTHON:-python3}" scripts/numeral_fonts.py glyphs build/preview/glyphs.json
node scripts/build_config_page.js
