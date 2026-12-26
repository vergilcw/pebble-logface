# ADR 0008 — LogFace draws the hands pixel by pixel

Status: **Accepted**. Replaces the drawing described in ADR 0005; its shapes, reach and center pin stand.

## Context
Hands were polygons filled by the SDK, with a 1 px anti-aliased stroke along their edges. On a real
Pebble Time 2 this did not look crisp:

- The SDK takes whole-pixel corners. Rounding them moved a hand's window off its axis: measured over
  every shape, width and minute, one side of the frame was up to 1.3 px thicker than the other.
- The fill and the edge stroke do not line up, so thin frames and stems showed runs of gray where
  they should be solid.
- Turning anti-aliasing off removes the gray but leaves the uneven frames, with steps and gaps.

## Decision
- A hand is made of **blades** (`LfBlade`): a bar with round ends, or a tapered profile, with an
  optional window. For each pixel LogFace works out how deep it lies inside the outline and the
  window, in sixteenths of a pixel, and writes it to the frame buffer (`lf_blade_shade`).
- A blade is described by the distance from its axis alone, so both sides and the window are alike
  by construction, at every angle and size.
- Bars have odd widths, centred on the pivot's pixel: upright and level hands have clean edges. The
  frame is 3 px at every width; the Paddle stem is 3 px, and black or white against the dial.
- A sharp tip stays a pixel wide to its end, and a window ends where it would close to less than
  about a pixel and a half, so neither breaks up into single pixels.
- **Edges** are a setting: sharp (no blending), slightly soft (default: half a pixel is blended) or
  smooth (a whole pixel).
- The center pin and second hand are blades too. The dial's ticks and markers remain SDK lines.
- The settings page's preview runs the same function in WebAssembly, so it draws the same pixels.

## Consequences
- `tests/test_hands.c` draws every shape, width, fill and edge setting at every minute and checks that
  the sides differ by less than half a pixel, the inside is solid and no outline is broken.
- Measured differences between the sides are now 0.05 px on average and 0.3 px at worst.
- It needs an 8-bit frame buffer, which both supported watches have. Older black-and-white watches
  would need a 1-bit version.
- The display list no longer holds the hands' outlines and is smaller.
