# Memory budget

Measured with `pebble build` (SDK 4.44), which reports each platform's usage after linking. The
limits are those of Pebble Time 2 (`emery`) and Pebble Round 2 (`gabbro`).

| | Pebble Time 2 | Pebble Round 2 | Limit |
|---|---|---|---|
| Resources (app_resources.pbpack) | 35 KB | 98 KB | 256 KB |
| RAM footprint (code, data, bss) | 22.0 KB | 24.7 KB | 128 KB |
| Free heap at start | 106 KB | 103 KB | |

## Fonts
- Only the digits 0–9 of each numeral font are bundled (`characterRegex`), so a compiled font is
  1.9–2.4 KB. Each resource is built only for the watch that uses it: Pebble Time 2 has one size
  per font (31 fonts), Pebble Round 2 three (21, 24 and 27 px), which is why its pack is larger.
- The app loads exactly one numeral font at a time (`fonts_load_custom_font`), about 2.4 KB of heap
  at most; Bitham comes from the firmware and costs no app memory.
- Resource names must not contain a digit other than the trailing pixel size: the SDK takes a
  font's size from the last number in the name, older SDKs from the first. Pixel fonts therefore
  use their design's name (`LF_LFNUM_GRID_TECH_RECT_32`), not its key (G3).

## Hands and layout
- Each redraw builds the face as a display list (`src/c/core/face.c`, ADR 0006): up to 200 drawing
  operations and 1000 points, about 5.6 KB of static memory, plus one static `LfHand` per hand
  kind (6 parts of up to 16 points and 3 halo outlines, about 1.1 KB each). The list is the price
  of drawing the same face in the settings page's preview; the busiest face (Round 2 with ticks,
  markers, halo, second hand and Quiet Time icon) uses about 110 operations and 410 points.
- Numeral layout (12 ink boxes) and the hands' clearance are computed once per layout change, not
  per redraw. The face redraws once a minute (once a second only with the second hand on).

## Headroom
Settings (M5), complications (M6b) and weather (M7) will add code, persisted settings and a few
small icons. With over 110 KB of heap and 150 KB of resource space free on Pebble Round 2, the
budget is not a constraint; the check to repeat at each milestone is the build's memory report.
