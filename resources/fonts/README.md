# Fonts

All fonts are licensed under the SIL Open Font License 1.1; each license file sits next to its font.
Only the digits 0–9 are bundled into the watch app (`characterRegex` in `package.json`).

| File | Source | Notes |
|------|--------|-------|
| `Rajdhani-SemiBold.ttf` | Rajdhani, from google/fonts | Unmodified |
| `ShareTech-Regular.ttf` | Share Tech, from google/fonts | Unmodified |
| `SairaExtraCondensed-SemiBold.ttf` | Saira ExtraCondensed, from google/fonts | Unmodified |
| `TekturLF-CondensedMedium.ttf` | Tektur, from google/fonts | Modified: static instance (wdth=75, wght=500) of the variable font, renamed "TekturLF Condensed Medium" |
| `ShouldersLF-TextSemiBold.ttf` | Big Shoulders Text, from google/fonts | Modified: static instance (wght=600) of the variable font, renamed "ShouldersLF Text SemiBold" |

Instances are made with `scripts/numeral_fonts.py instance <variable.ttf> <out.ttf> AXIS=VALUE...`.

After adding or changing a font, run `scripts/numeral_fonts.py` (with the pebble-tool Python, which
has freetype-py). It picks each font's pixel size from a target digit height, writes the font
resources in `package.json`, and regenerates `src/c/numeral_fonts_gen.h` with the digit ink metrics
that the watch app uses to place and space numerals.
