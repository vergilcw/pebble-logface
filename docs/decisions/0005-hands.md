# ADR 0005 — Hands: styles, reach and the center pin

Status: **Proposed**

## Context
Requirements D1, D2, D12 and S1 ask for hour and minute hands with independent colors and a choice of styles (solid, outlined with a hollow center, optional stems), an optional second hand, and the Bluetooth connection shown as the center cap. The face is aviator-style, and Pebble Time 2's rectangular screen leaves more room towards its corners than towards its sides.

## Decision
- Hand geometry is pure code in `src/c/core/hands.c`, unit-tested on the host. A hand is a **shape** drawn with a **fill** at a **width**:
  - Shapes (`LfHandShape`), each with its own hour and minute hand: **Standard** (round-ended bar; hour and minute hands the same width), **Paddle** (a thin stem, then a long round-ended paddle, in the spirit of the Fourier hands), **Sword** (a blade widening towards a sharp point), **Baton** (square-ended bar), **Alpha** (leaf-shaped, widest mid-way), **Dauphine** (widest just past the pivot, tapering straight to a point) and **Pencil** (a straight bar ending in a pencil point). These follow common analog and pilot's-watch hand shapes, not any one watch's hands. Arrow and Syringe shapes were tried and dropped.
  - Fills (`LfHandFill`), chosen per hand: **solid** (the hand color), **hollow** (outline only, transparent inside: numerals or the other hand show through) and **lume** (the lume color inside the outline).
  - Widths (`LfHandWidth`): small, medium and large, 0.75x, 1x and 1.33x the medium width of the shape's body; outlines are 2 px (3 px at large).
  - The outline has its own color, the hand's color unless set otherwise.
- A shape is one to three parts described along the hand's axis: positions as a fraction of the hand's length plus a pixel offset, widths in pixels, so one description serves every length and display. The body takes the fill; a stem is always solid. Paddle's hour hand has a solid end, its last fifth, when it is hollow or lume.
- Lengths are standardized: every shape's tip is at the hand's full reach and every shape starts 4 px behind the pivot.
- Reach: the minute hand's tip stays 3 px clear of the numerals (or, without numerals, of the ticks and markers); the hour hand is 62 % of the minute hand's reach in its own direction.
  - Pebble Round 2: one reach for every direction, the distance to the nearest numeral.
  - Pebble Time 2: the distance along the hand's direction to the edge of the largest centered rectangle clear of the numeral rows and columns, capped by an oval 1.12 times that rectangle's size. Hands lengthen towards the corners, but only moderately; reaching all the way into the corners made diagonal hands look too long.
- Center pin (S1): a filled dot while the phone is connected, an open ring when it is not. The ring's inside is the dial color rather than transparent, so it reads as open over the roots of the hands. The app redraws on connection changes as well as once a minute.
- Colors follow the theme defaults (hour black, minute cobalt blue, lume pastel yellow, pin black) with black-and-white fallbacks; they become theme settings in M5. Until then shape, fills, width and outline color are build switches (`LF_HANDS`, `LF_HOUR_FILL`, `LF_MINUTE_FILL`, `LF_HAND_WIDTH`, `LF_OUTLINE`).

## Consequences
- Adding a shape is a table entry, not drawing code; every shape gets every fill and width.
- Hand lengths are recomputed each minute from cached numeral boxes; no per-frame work.
- The second hand (D2, off by default) and stems as an option on every shape (D12) remain to do.
