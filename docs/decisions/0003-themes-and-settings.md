# ADR 0003 — Themes as base presets plus per-element overrides

Status: **Proposed**

## Decision
- A **theme** is a full set of element colors (background, numerals, markers, minute ticks, hour hand, minute hand, second hand, center cap, complications).
- Built-in themes: Light, Dark, Night. The **active look = chosen theme + any per-element overrides**.
- **Custom themes** are saved snapshots of a full look, stored in the phone config page's local storage (several slots) with the active one also stored on the watch.
- "Reset to defaults" returns to the shipped default look.
- Configuration page: a **small custom HTML/JS page** rather than Clay. Clay is built for forms, not a live drawing of the face or named theme slots, and some developers report problems with it in the current Pebble app. The page is served from GitHub Pages and opened from PebbleKit JS.
- The page includes a **live preview**: a JavaScript drawing of the face that reuses the same layout rules as the watch (shared constants and test fixtures keep the two in sync; CI compares preview renders with emulator screenshots).

- The settings page is **compact**: each choice appears once, with as few separate controls as express it, and options that are special cases of a general control are folded into it. For hands this means:
  - a hand has a **frame color** (the outline) and an **interior color**, which defaults to the lume color, plus an **interior transparency** (0 % or 100 %): "solid" is an interior in the hand color, "lume" the default interior, and "hollow" a 100 % transparent interior, so no separate fill control is needed;
  - the window span (percent of the hand's length) shows only when the interior differs from the frame;
  - fonts are chosen with three menus, font, weight and size (D6).

## Consequences
- The watch only stores the active look → small, fast, works offline.
- Theme management and preview live on the phone, where they're easier to build and test.
- − Two renderers (C on the watch, JS in the preview) to keep consistent.
