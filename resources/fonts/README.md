# Fonts

All fonts are licensed under the SIL Open Font License 1.1; each license file sits next to its font.
Only the digits 0–9 are bundled into the watch app (`characterRegex` in `package.json`).

Every candidate is a LogFace derivative of an OFL font, made with
`scripts/numeral_fonts.py derive SRC DST "FAMILY" [AXIS=VALUE...]`:

- a static instance of variable fonts at the axis values below,
- digits only,
- a plain vertical-stroke "1" in place of the font's own (same stroke width and height), so that
  10, 11 and 12 are only slightly wider than a single digit.

Because they are modified, they carry new family names, as the OFL requires (Aldrich is a Reserved
Font Name).

| File | Source (google/fonts) | Instance |
|------|------------------------|----------|
| `LFNumeralsA-Regular.ttf` "LF Numerals A" | Aldrich Regular | static |
| `LFNumeralsB-Regular.ttf` "LF Numerals B" | Rajdhani SemiBold | static |
| `LFNumeralsC-Regular.ttf` "LF Numerals C" | Oxanium (variable) | wght=500 |
| `LFNumeralsD-Regular.ttf` "LF Numerals D" | Saira (variable) | wdth=100, wght=500 |
| `LFNumeralsE-Regular.ttf` "LF Numerals E" | Tomorrow Medium | static |

After adding or changing a font, run `scripts/numeral_fonts.py` (with the pebble-tool Python, which
has freetype-py). It picks each font's pixel size from a target digit height, writes the font
resources in `package.json`, and regenerates `src/c/numeral_fonts_gen.h` with the digit ink metrics
that the watch app uses to place and space numerals.
