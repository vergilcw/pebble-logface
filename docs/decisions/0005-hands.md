# ADR 0005 — Hands: styles, reach and the center pin

Status: **Proposed**

## Context
Requirements D1, D2, D12 and S1 ask for hour and minute hands with independent colors and a choice of styles (solid, outlined with a hollow center, optional stems), an optional second hand, and the Bluetooth connection shown as the center cap. The face is aviator-style, and Pebble Time 2's rectangular screen leaves more room towards its corners than towards its sides.

## Decision
- Hand geometry is pure code in `src/c/core/hands.c`, unit-tested on the host. A hand is a **shape** drawn with a **fill** at a **width**:
  - Shapes (`LfHandShape`), each with its own hour and minute hand: **Standard** (round-ended bar; hour and minute hands the same width), **Paddle** (a thin stem that steps at once into a long round-ended paddle, on both hands, in the spirit of the Fourier hands), **Sword** (a blade widening towards a sharp point), **Baton** (square-ended bar), **Alpha** (leaf-shaped, widest mid-way), **Dauphine** (widest just past the pivot, tapering straight to a point) and **Pencil** (a straight bar ending in a pencil point). These follow common analog and pilot's-watch hand shapes, not any one watch's hands. Arrow and Syringe shapes were tried and dropped.
  - Fills (`LfHandFill`), chosen per hand: **solid** (the hand color inside a frame of the outline color), **hollow** (the frame only, with a transparent window: numerals or the other hand show through) and **lume** (the window filled with the lume color).
  - Hollow and lume hands have a **window** spanning a set range of the hand's length, in percent from the pivot out (default **10–75 %**, so the outer quarter of the hand stays solid), on hour and minute hands alike. The window's sides follow the hand's edges, inset by the frame thickness measured square to each edge, so the frame is equally thick along slanted and straight edges. Round-tipped hands (Standard, Paddle) get a pill-shaped window; pointed and square hands get straight window ends. A window that would run past a pointed hand's narrowing ends in its own point.
  - Widths (`LfHandWidth`): small, medium and large, 0.75x, 1x and 1.33x the medium width of the shape's body; frames are 2 px (3 px at large).
  - The outline has its own color, the hand's color unless set otherwise.
- A shape is a body (and for Paddle, stems) described along the hand's axis: positions as a fraction of the hand's length plus a pixel offset, widths in pixels, so one description serves every length and display. Each outline is symmetric, so it is held as one side. Solid and lume hands are the outer shape in the outline color with the window drawn over it; a hollow hand is the frame alone, drawn as two halves, one either side of the axis, because a Pebble polygon cannot have a hole. The halves overlap by a pixel along the axis where the frame is solid, so no seam shows. Stems are always solid and end where the window begins.
- **Contrast halo** (optional, black or white): a narrow line around every hand's outer outline and around the pin, drawn under the hand so about a pixel shows outside it. It keeps hands legible where they cross the numerals, each other or a dial of similar color.
- **Second hand** (D2, off by default): a 2 px needle with a 14 px counterweight, reaching as far as the minute hand, in three styles: **straight**; **diamond**, a 10 px wide diamond over the outer 28 % of the hand; and **set-back circle**, a 14 px disc (a 16-sided polygon, so it stays round at that size) centered at 80 % of the length with the needle running on to the tip. (An arrowhead tip was tried first and replaced by the diamond.) When it is on, the face redraws every second instead of every minute.
- Lengths are standardized: every shape's tip is at the hand's full reach and every shape starts 4 px behind the pivot.
- Reach: the minute hand's tip stays 3 px clear of the numerals (or, without numerals, of the ticks and markers); the hour hand is 62 % of the minute hand's reach in its own direction.
  - Pebble Round 2: one reach for every direction, the distance to the nearest numeral.
  - Pebble Time 2: the distance along the hand's direction to the edge of the largest centered rectangle clear of the numeral rows and columns, capped by an oval 1.12 times that rectangle's size. Hands lengthen towards the corners, but only moderately; reaching all the way into the corners made diagonal hands look too long.
- Center pin (S1): a fixed 6 px disc that the hands run into, ringed by a 1 px line in the contrast color (the dial color unless the halo is black). With a second hand it takes the second hand's color, as the hub the second hand turns on; otherwise it has its own color. It is filled while the phone is connected and an open ring when it is not; the ring's inside is the dial color rather than transparent, so it reads as open over the roots of the hands. The app redraws on connection changes as well as once a minute.
- Colors follow the theme defaults (hour black, minute cobalt blue, lume pastel yellow, pin black) with black-and-white fallbacks; they become theme settings in M5. Until then shape, fills, width and outline color are build switches (`LF_HANDS`, `LF_HOUR_FILL`, `LF_MINUTE_FILL`, `LF_HAND_WIDTH`, `LF_OUTLINE`, `LF_HALO`, `LF_SECONDS`, `LF_WINDOW_FROM`, `LF_WINDOW_TO`).

## Consequences
- Adding a shape is a table entry, not drawing code; every shape gets every fill and width.
- Hand lengths are recomputed each minute from cached numeral boxes; no per-frame work.
- Stems as an option on every shape (D12) remain to do.
