# ADR 0006 — Live preview from the watch's own face code

Status: **Accepted** (M6); the hands are drawn by shared code since ADR 0008

## Context
Requirement G4 asks for a live preview of the face in the settings page, and ADR 0003 planned
"a JavaScript drawing of the face that reuses the same layout rules as the watch". A second,
hand-written renderer would drift from the watch with every change to the numerals, hands or
layout, and the face is tuned to the pixel (numeral spacing, hand windows, pixel fonts).

## Decision
- **One face, two runners.** `src/c/core/face.c` builds the whole face as a **display list**:
  rectangles, lines, filled polygons, outlines, discs and digits, in drawing order, with every
  color already resolved from the settings, the theme and the moment. The watch (`main.c`) runs
  the list with the SDK's drawing calls. The settings page runs the same list, built by the same
  C compiled to **WebAssembly** (`src/preview/face_wasm.c`, clang's wasm32 target, no C library),
  with its own small pixel renderer (`src/preview/preview.js`) at the watch's resolution.
  Moving the drawing into `face.c` changed no pixel on the watch: emulator screenshots of six
  configurations on both watches were identical before and after.
- **Numerals are the watch's own pixels.** Bundled fonts are rasterized for the preview exactly
  as the SDK's font compiler does (FreeType monochrome at the same pixel size,
  `scripts/numeral_fonts.py glyphs`). Pebble's built-in Bitham fonts have no font file, so their
  digits were read off emulator screenshots once (`scripts/capture_system_glyphs.py`, kept in
  `src/preview/system_glyphs.json`).
- **Colors as the display shows them.** The preview and the color swatches use pebble-tool's
  screenshot color correction for the reflective display (64 entries, MIT licence), so a
  cobalt minute hand looks as muted as it does on the watch. Pebble Round 2's visible area uses
  pebble-tool's screen mask.
- **One file.** The page must be a single bundled file (ADR 0003), so `scripts/build_preview.sh`
  assembles `src/config/index.html` from `src/config/page.html`, the settings encoder, the
  renderer, the WebAssembly (about 17 KB) and the glyphs (all 23 fonts at the Time 2 size and
  the three Round 2 sizes, about 125 KB). The page is committed, so building the watch app needs
  no clang; it records a hash of its sources, and `make test` fails when a source changed
  without rebuilding it.
- **Checked against the emulator.** CI renders the default look in each theme on both watches
  with the WebAssembly and glyphs inside the committed page and compares them with the
  emulator screenshots (`scripts/compare_preview.js`): at least 98 % of pixels must match. In
  practice 99.4–99.6 % match; the rest are anti-aliased edges, where the preview's 4 × 4
  coverage blend approximates the firmware's.

## Consequences
- The watch builds the display list on each redraw: about 6 KB more RAM (`docs/memory-budget.md`).
- Changing how the face looks means changing `face.c` (or what it calls); the preview follows
  after `scripts/build_preview.sh`.
- The preview shows 10:09:30 with the phone connected; Quiet Time and disconnection are not
  previewed.
- − Rebuilding the page needs clang with wasm-ld, Python with freetype-py and Node.
