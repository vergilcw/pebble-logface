# ADR 0003 — Themes as base presets plus per-element overrides

Status: **Accepted** (M5); the live preview and saved custom themes follow in M6

## Decision
- A **theme** is a full set of element colors (background, numerals, markers, minute ticks, hour hand, minute hand, second hand, center cap, complications).
- Built-in themes: Light, Dark, Night. The **active look = chosen theme + any per-element overrides**.
- Overrides are kept **per theme**: with automatic switching (T6) one color cannot suit a white Light dial, a black Dark dial and the plain Night look at once, so each look has its own 12 overrides. The watch stores all three (36 bytes of the 58-byte settings block, `src/c/core/settings.h`).
- **Custom themes** ("saved looks" on the page, T3–T5) are named snapshots of the appearance: numerals, hands and the colors of all three themes, but not theme switching or signals, so a look can be swapped without undoing those. Up to 20 are kept by the phone-side script (`src/pkjs/looks.js`, in its `localStorage`); the watch only holds the active settings. A look can be shared as a short code (`LF1-` and base64url of its 11 appearance bytes plus its color overrides, about 20–40 characters), and "LogFace default" is always listed first (T4).
- "Reset to defaults" returns to the shipped default look.
- Configuration page: a **small custom HTML/JS page** rather than Clay. Clay is built for forms, not a live drawing of the face or named theme slots, and some developers report problems with it in the current Pebble app.
- The page is **bundled in the app** (`package.json` `"configPage": "src/config/index.html"`, one self-contained file) rather than hosted: it opens offline, needs no web host, and always matches the installed version. It talks to the phone-side script with `Pebble.sendMessage('pkjs', ...)`; the script keeps the settings in its `localStorage` and sends them to the watch as one byte array. This needs the current Pebble app (manifest version 2); older apps that can only open a hosted page are not supported.
- The page includes a **live preview**: a JavaScript drawing of the face that reuses the same layout rules as the watch (shared constants and test fixtures keep the two in sync; CI compares preview renders with emulator screenshots).

- The settings page is **compact**: each choice appears once, with as few separate controls as express it, and options that are special cases of a general control are folded into it. For hands this means:
  - a hand has a **frame color** (the outline) and an **interior color**, which defaults to the lume color, plus an **interior transparency** (0 % or 100 %): "solid" is an interior in the hand color, "lume" the default interior, and "hollow" a 100 % transparent interior, so no separate fill control is needed;
  - the window span (percent of the hand's length) shows only when the interior differs from the frame;
  - fonts are chosen with three menus, font, weight and size (D6).

## Consequences
- The watch only stores the active look → small, fast, works offline.
- Theme management and preview live on the phone, where they're easier to build and test.
- − Two renderers (C on the watch, JS in the preview) to keep consistent.
