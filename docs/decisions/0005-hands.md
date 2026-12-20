# ADR 0005 — Hands: styles, reach and the center pin

Status: **Proposed**

## Context
Requirements D1, D2, D12 and S1 ask for hour and minute hands with independent colors and a choice of styles (solid, outlined with a hollow center, optional stems), an optional second hand, and the Bluetooth connection shown as the center cap. The face is aviator-style, and Pebble Time 2's rectangular screen leaves more room towards its corners than towards its sides.

## Decision
- Hand geometry is pure code in `src/c/core/hands.c`, unit-tested on the host. A hand is one to three parts; each part is a polygon in screen pixels that is either **filled** or **stroked along its outline**, in the hand's own color or a lume color. Parts are described along the hand's axis: positions as a fraction of the hand's length plus a pixel offset, widths in pixels, so one description serves every length and both displays. Round ends are half circles of four segments.
- An outlined part is drawn as round-capped strokes from point to point and is never filled, so its inside is **transparent**: numerals, the other hand or anything else behind it stays visible.
- Styles (`LfHandStyle`), each with its own hour and minute hand:
  - **Standard**: hour and minute hands the same width (7 px), round ends, distinguished by length and color.
  - **Outline**: a thin stem from the pivot, then an outlined hour hand with a transparent hollow and a solid minute hand that widens out of its stem. This is the default look in the requirements (§5).
  - Five aviator-style alternatives, drawn from the common pilot-watch hand shapes (generic shapes, not any one watch's hands): **Sword** (tapered blades with sharp points), **Syringe** (thin shaft, long pointed barrel, needle tip), **Arrow** (thin shaft ending in a broad triangular head), **Baton** (square-ended bar with a lume stripe) and **Alpha** (leaf-shaped, widest mid-way).
- Reach: the minute hand's tip stays 3 px clear of the numerals (or, without numerals, of the ticks and markers); the hour hand is 62 % of the minute hand's reach in its own direction.
  - Pebble Round 2: one reach for every direction, the distance to the nearest numeral.
  - Pebble Time 2: the largest centered rectangle clear of the numeral rows and columns; each hand's reach is the distance to that rectangle's edge along its direction, so hands lengthen towards the corners and shorten towards the sides as the time changes.
- Center pin (S1): a filled dot while the phone is connected, an open ring when it is not. The ring's inside is the dial color rather than transparent, so it reads as open over the roots of the hands. The app redraws on connection changes as well as once a minute.
- Colors follow the theme defaults (hour black, minute cobalt blue, lume pastel yellow, pin black) with black-and-white fallbacks; they become theme settings in M5. Until then the style is chosen at build time with `LF_HANDS=<0..6>`.

## Consequences
- Adding a style is a table entry, not drawing code.
- Hand lengths are recomputed each minute from cached numeral boxes; no per-frame work.
- The second hand (D2, off by default) and stems as a per-hand option (D12) remain to do.
