# Fonts

Only the digits 0–9 are bundled into the watch app (`characterRegex` in `package.json`).

There are two kinds of candidate numeral fonts, in a standard and a bold rendition (Aldrich, which
has no bold weight, in its standard weight only):

- `LFNumeralsA-Regular.ttf` and `LFNumerals{J,K,P,Q}-{Regular,Bold}.ttf`: derivatives of fonts under the SIL Open Font License
  1.1; each family's license file (`LFNumerals{A,J,K,P,Q}-OFL.txt`) sits next to its fonts.
- `LFNumerals{G3,G4,X5,X7,X9,L1,L2,L3}{,B}-{Rect,Round,Large}.ttf`: LogFace's own pixel numerals (the `B`
  keys are the bold renditions), generated from `scripts/pixel_numerals.py` (see below). They
  contain no outlines from any other font.

## Derived fonts

Every derived candidate is a LogFace derivative of an OFL font, made with
`scripts/numeral_fonts.py derive SRC DST "FAMILY" [--one=stem|trim] [AXIS=VALUE...]`:

- a static instance of variable fonts at the axis values below,
- digits only,
- a narrower "1", so that 10, 11 and 12 are only slightly wider than a single digit: either a
  plain vertical stroke at the font's own stroke width and height (`--one=stem`, fonts A and Q), or
  the font's own 1 with any foot folded into the stroke and its flag kept in its own shape but
  shortened to about half a stroke width (`--one=trim`, fonts J, K and P),
- a plain zero no wider than the typical digit or 0.8 of its height: Orbitron's slashed counter is
  filled back in, and over-wide zeros (Aldrich, Chakra Petch, Jost, IBM Plex Sans Condensed,
  Orbitron) lose a vertical slice from their middle (`scripts/numeral_fonts.py zero FONT...`
  applies this to fonts derived before the rule).

Because they are modified, they carry new family names, as the OFL requires (Aldrich and Orbitron are
Reserved Font Names, and Plex is reserved by IBM).

| File | Source (google/fonts) | Instance |
|------|------------------------|----------|
| `LFNumeralsA-Regular.ttf` "LF Numerals A" | Aldrich Regular | static |
| `LFNumeralsP-Regular.ttf` "LF Numerals P" | Chakra Petch SemiBold | static |
| `LFNumeralsP-Bold.ttf` "LF Numerals P Bold" | Chakra Petch Bold | static |
| `LFNumeralsQ-Regular.ttf` "LF Numerals Q" | Orbitron (variable) | wght=500 |
| `LFNumeralsQ-Bold.ttf` "LF Numerals Q Bold" | Orbitron (variable) | wght=700 |
| `LFNumeralsJ-Regular.ttf` "LF Numerals J" | Jost (variable) | wght=500 |
| `LFNumeralsJ-Bold.ttf` "LF Numerals J Bold" | Jost (variable) | wght=700 |
| `LFNumeralsK-Regular.ttf` "LF Numerals K" | IBM Plex Sans Condensed SemiBold | static |
| `LFNumeralsK-Bold.ttf` "LF Numerals K Bold" | IBM Plex Sans Condensed Bold | static |

## LogFace pixel numerals

Drawn on the watch's pixel grid by `scripts/pixel_numerals.py`, one design per digit height: 24 px
in the `-Rect` file (Pebble Time 2, and Pebble Round 2's middle size), 21 px in the `-Round` file
(Pebble Round 2's standard size) and 27 px in the `-Large` file (its largest size). Each pixel
becomes a 64-unit square at 32 px per em; the font compiler renders them at 32 px, which reproduces
the design exactly (`pixel_numerals.py build` checks every digit with FreeType). The grid designs
keep to the Pebble Iconography Style Guide's permitted angles (see ADR 0004); the line designs are
drawn from straight strokes with round ends.

| Key | Family | Idea |
|-----|--------|------|
| G3, G3B | LF Numerals Grid Tech (Bold) | IBM Plex Sans spirit: squarish bowls, tight 45° corners, ends sliced at 45° |
| G4, G4B | LF Numerals Grid Square (Bold) | Bai Jamjuree spirit: wide squared forms, small cuts, square counters, open 4 |
| X5, X5B | LF Numerals Contrast (Bold) | 5-px verticals, 3-px horizontals, square corners (bold: 6 px and 4 px) |
| X7, X7B | LF Numerals Segment (Bold) | seven pointed segments, after the first digital watches |
| X9, X9B | LF Numerals Block (Bold) | square-cornered block forms, open 4 (formerly Stencil, without its breaks) |
| L1, L1B | LF Numerals Line (Bold) | drawn from straight lines with round ends; square corners, wide (19 px / 17 px) |
| L2, L2B | LF Numerals Line Narrow (Bold) | Line at two-thirds width (16 px / 14 px) |
| L3, L3B | LF Numerals Line Soft (Bold) | Line with outer corners cut at 45° |

Standard renditions use 3-px strokes and bold ones 4-px strokes (except Contrast), in cells one or
two pixels wider so the counters stay open.

To change a design, edit `scripts/pixel_numerals.py`, preview it with
`scripts/pixel_numerals.py sheet out.png` or `show KEY rect`, then run `scripts/pixel_numerals.py build`
(Python with fontTools and freetype-py).

## Pebble system fonts

Candidates may also be Pebble system fonts, which are built into the watch firmware and are not
bundled here: Bitham 42 Medium Numbers and Bitham 42 Bold (30 px digits), Bitham 34 Medium Numbers
(24 px) and Bitham 30 Black (21 px). Their digit ink metrics were measured on the emulators and are
listed in `SYSTEM_FONTS` in `scripts/numeral_fonts.py`.

## Regenerating metrics

After adding or changing a font, run `scripts/numeral_fonts.py` (with the pebble-tool Python, which
has freetype-py). It picks each font's pixel size from a target digit height, writes the font
resources in `package.json`, and regenerates `src/c/numeral_fonts_gen.h` with the digit ink metrics
that the watch app uses to place and space numerals.
