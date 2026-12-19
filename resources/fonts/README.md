# Fonts

Only the digits 0–9 are bundled into the watch app (`characterRegex` in `package.json`).

There are two kinds of candidate numeral fonts:

- `LFNumerals{A–R}-Regular.ttf`: derivatives of fonts under the SIL Open Font License 1.1; each
  license file sits next to its font.
- `LFNumerals{G1–G4,X1–X9,L1–L3}-{Rect,Round}.ttf`: LogFace's own pixel numerals, generated from
  `scripts/pixel_numerals.py` (see below). They contain no outlines from any other font.

## Derived fonts

Every derived candidate is a LogFace derivative of an OFL font, made with
`scripts/numeral_fonts.py derive SRC DST "FAMILY" [AXIS=VALUE...]`:

- a static instance of variable fonts at the axis values below,
- digits only,
- a narrower "1", so that 10, 11 and 12 are only slightly wider than a single digit: either a
  plain vertical stroke at the font's own stroke width and height (`--one=stem`, fonts A–E, Q and R), or
  the font's own 1 with any foot folded into the stroke and its flag kept in its own shape but
  shortened to about half a stroke width (`--one=trim`, fonts F–P).

Because they are modified, they carry new family names, as the OFL requires (Aldrich and Orbitron are
Reserved Font Names, and Plex is reserved by IBM).

| File | Source (google/fonts) | Instance |
|------|------------------------|----------|
| `LFNumeralsA-Regular.ttf` "LF Numerals A" | Aldrich Regular | static |
| `LFNumeralsB-Regular.ttf` "LF Numerals B" | Rajdhani SemiBold | static |
| `LFNumeralsC-Regular.ttf` "LF Numerals C" | Oxanium (variable) | wght=500 |
| `LFNumeralsD-Regular.ttf` "LF Numerals D" | Saira (variable) | wdth=100, wght=500 |
| `LFNumeralsE-Regular.ttf` "LF Numerals E" | Tomorrow Medium | static |
| `LFNumeralsF-Regular.ttf` "LF Numerals F" | B612 Bold | static |
| `LFNumeralsG-Regular.ttf` "LF Numerals G" | Barlow Semi Condensed SemiBold | static |
| `LFNumeralsH-Regular.ttf` "LF Numerals H" | Overpass (variable) | wght=600 |
| `LFNumeralsI-Regular.ttf` "LF Numerals I" | Roboto Condensed (variable) | wght=600 |
| `LFNumeralsJ-Regular.ttf` "LF Numerals J" | Jost (variable) | wght=500 |
| `LFNumeralsK-Regular.ttf` "LF Numerals K" | IBM Plex Sans Condensed SemiBold | static |
| `LFNumeralsL-Regular.ttf` "LF Numerals L" | Titillium Web SemiBold | static |
| `LFNumeralsM-Regular.ttf` "LF Numerals M" | Public Sans (variable) | wght=600 |
| `LFNumeralsN-Regular.ttf` "LF Numerals N" | Sofia Sans Semi Condensed (variable) | wght=600 |
| `LFNumeralsO-Regular.ttf` "LF Numerals O" | Bai Jamjuree SemiBold | static |
| `LFNumeralsP-Regular.ttf` "LF Numerals P" | Chakra Petch SemiBold | static |
| `LFNumeralsQ-Regular.ttf` "LF Numerals Q" | Orbitron (variable) | wght=500 |
| `LFNumeralsR-Regular.ttf` "LF Numerals R" | Goldman Regular | static |

## LogFace pixel numerals

Drawn on the watch's pixel grid by `scripts/pixel_numerals.py`, one design per display height (24 px
for Pebble Time 2 in the `-Rect` file, 21 px for Pebble Round 2 in the `-Round` file). Each pixel
becomes a 64-unit square at 32 px per em; the font compiler renders them at 32 px, which reproduces
the design exactly (`pixel_numerals.py build` checks every digit with FreeType). The grid designs
keep to the Pebble Iconography Style Guide's permitted angles (see ADR 0004); the line designs are
drawn from straight 3-px strokes with round ends.

| Key | Family | Idea |
|-----|--------|------|
| G1 | LF Numerals Grid Neo | Public Sans spirit: neo-grotesque, small 2:1/1:1/1:2 curves, straight 1:2 7 |
| G2 | LF Numerals Grid Geo | Jost spirit: roundest bowls the rules allow, flat-topped 3, 1:2 spines on 6, 7, 9 |
| G3 | LF Numerals Grid Tech | IBM Plex Sans spirit: squarish bowls, tight 45° corners, ends sliced at 45° |
| G4 | LF Numerals Grid Square | Bai Jamjuree spirit: wide squared forms, small cuts, square counters, open 4 |
| X1 | LF Numerals Offcut | one big 45° cut on every top-right corner |
| X2 | LF Numerals Overhang | bars of 2, 5, 6, 7, 9 run past their bowls; 4's stem starts low |
| X3 | LF Numerals Tophat | high waist: small upper bowls over full lower ones |
| X4 | LF Numerals Inline | heavy 5-px verticals engraved with a 1-px line |
| X5 | LF Numerals Contrast | 5-px verticals, 3-px horizontals, square corners |
| X6 | LF Numerals Lean | geometric forms leaning 1 px every 4 rows |
| X7 | LF Numerals Segment | seven pointed segments, after the first digital watches |
| X8 | LF Numerals Lozenge | big 45° cuts on top-left and bottom-right corners only |
| X9 | LF Numerals Stencil | square forms, each bowl bridged by 1-px stencil breaks |
| L1 | LF Numerals Line | drawn from straight 3-px lines with round ends; square corners, wide (19 px / 17 px) |
| L2 | LF Numerals Line Narrow | Line at two-thirds width (16 px / 14 px) |
| L3 | LF Numerals Line Soft | Line with outer corners cut at 45° |

To change a design, edit `scripts/pixel_numerals.py`, preview it with
`scripts/pixel_numerals.py sheet out.png` or `show KEY rect`, then run `scripts/pixel_numerals.py build`
(Python with fontTools and freetype-py).

## Pebble system fonts

Candidates may also be Pebble system fonts, which are built into the watch firmware and are not
bundled here: Bitham 42 Bold (`FONT_KEY_BITHAM_42_BOLD`, 30 px digits) and Bitham 30 Black
(`FONT_KEY_BITHAM_30_BLACK`, 21 px digits). Their digit ink metrics were measured on the emery and
gabbro emulators and are listed in `SYSTEM_FONTS` in `scripts/numeral_fonts.py`.

## Regenerating metrics

After adding or changing a font, run `scripts/numeral_fonts.py` (with the pebble-tool Python, which
has freetype-py). It picks each font's pixel size from a target digit height, writes the font
resources in `package.json`, and regenerates `src/c/numeral_fonts_gen.h` with the digit ink metrics
that the watch app uses to place and space numerals.
