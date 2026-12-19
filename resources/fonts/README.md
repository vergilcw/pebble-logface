# Fonts

All fonts are licensed under the SIL Open Font License 1.1; each license file sits next to its font.
Only the digits 0–9 are bundled into the watch app (`characterRegex` in `package.json`).

Every candidate is a LogFace derivative of an OFL font, made with
`scripts/numeral_fonts.py derive SRC DST "FAMILY" [AXIS=VALUE...]`:

- a static instance of variable fonts at the axis values below,
- digits only,
- a narrower "1", so that 10, 11 and 12 are only slightly wider than a single digit: either a
  plain vertical stroke at the font's own stroke width and height (`--one=stem`, fonts A–E), or
  the font's own 1 with any foot folded into the stroke and its flag kept in its own shape but
  shortened to about half a stroke width (`--one=trim`, fonts F–O).

Because they are modified, they carry new family names, as the OFL requires (Aldrich is a Reserved
Font Name, and Plex is reserved by IBM).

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

After adding or changing a font, run `scripts/numeral_fonts.py` (with the pebble-tool Python, which
has freetype-py). It picks each font's pixel size from a target digit height, writes the font
resources in `package.json`, and regenerates `src/c/numeral_fonts_gen.h` with the digit ink metrics
that the watch app uses to place and space numerals.
