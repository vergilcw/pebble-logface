# LogFace — Requirements

Status: **Draft** · Targets: Pebble Time 2 (`emery`, 200×228 rect) and Pebble Round 2 (`gabbro`, 260×260 round)

## 1. Vision

A clean, large, highly legible analog watch face built for everyday use, with
deep per-element customization. On round hardware the default look is
aviator-style: big numerals, bold hands and markers, no decorative styling.

LogFace is an **original** watch face. It takes inspiration from the qualities of
classic minimalist analog faces (clean layout, big type, per-element colors) but
does not copy any other watch face's code, artwork, name or font files.

## 2. Design principles

1. **Legibility first.** Every default must read at a glance, in sunlight and in dim light.
2. **Utility, no flair.** No ornamental textures, gradients or shadows by default.
3. **Customizable, not complicated.** Sensible defaults; advanced options grouped and collapsible.
4. **Battery-respectful.** Minute-level redraws by default; second hand optional.
5. **Same face, two shapes.** Rect and round share one layout engine; per-shape defaults differ.

## 3. Functional requirements

### 3.1 Dial
| ID | Requirement | Priority |
|----|-------------|----------|
| D1 | Hour and minute hands, each with independent color and width/style | Must |
| D2 | Optional second hand (off by default): a narrow needle, straight, with a diamond tip or with a set-back circle; while it is on, the center pin takes its color | Must |
| D3 | Hour markers: none · lines · dots · **triangles** · numerals; more styles in D14 | Must |
| D4 | Numerals: all 12 · cardinal (12/3/6/9) · none | Must |
| D5 | **Minute ticks** mode: off · all · **current 5-minute segment only** · all, with the current 5-minute segment emphasized; independent color | Must |
| D6 | Font choice for numerals from a set of legible, openly licensed fonts (or Pebble system fonts). Chosen in settings with three menus: **font**, **weight** (standard · bold, where the font has a designed bold) and **size** (Round 2: 21 · 24 · 27 px digits) | Must |
| D7 | Round layout follows the bezel; rect layout uses the full rectangle (numerals hug the edges) | Must |
| D8 | Respects the unobstructed area (Timeline Quick View) | Should |
| D9 | Separate colors for all hour markers and for the cardinal markers (12/3/6/9) | Must |
| D10 | Marker line weight: thin · thick | Must |
| D12 | Hand shapes (Standard · Paddle · Sword · Baton · Alpha · Dauphine · Pencil), each with a fill (solid · hollow with a transparent window · lume), a window span in percent of the hand's length from the pivot (default 10–75 %, the outer end solid; pill-shaped on round-tipped hands, straight-ended on the others), a width (small · medium · large: only the widest part grows, the frame and the narrow root of a tapered hand stay the same) and an outline color; **edges** sharp · slightly soft (default) · smooth; both sides of a hand and its window always alike (ADR 0008); Paddle's stem black on a light dial and white on a dark one; an optional narrow contrast halo (black · white) around the hands and the center pin; optional thin stem between the pivot and the hand body; fill chosen per hand | Should |
| D11 | Second hand can be limited to a daily time window. On a low battery it **jumps every 2 seconds** from 20% and **every 4 seconds** from 10%, with a redraw only at each jump | Should |
| D14 | **Hour marker styles, Pebble Round 2 only** (pilot and diver dial vocabulary, in LogFace's own drawing): baton (bar), **lume rectangle** (an outlined bar filled with the lume color), round lume dot, **triangle**, double baton, none | Should |
| D15 | **Noon marker** (Pebble Round 2 only) distinct from the others: same as the rest · larger · inverted triangle · triangle with two dots (pilot) · double baton; optionally emphasized cardinals (3, 6, 9) | Should |
| D13 | Pebble Time 2: optional **minute track** around the whole edge, the hour ticks heavier: all ticks short while the numerals show (they move in 4 px to make room), all of normal length without numerals; slanted ticks are 1 px deeper, and doubled near the corners, to keep the visual weight of the upright ones | Should |

### 3.2 Center & status
| ID | Requirement | Priority |
|----|-------------|----------|
| S1 | **Bluetooth status as the center cap:** filled dot = connected, hollow ring = disconnected, or the reverse (default) | Must |
| S2 | Optional vibration on disconnect (three quick pulses; respects Quiet Time) | Should |
| S4 | Optional hourly vibration within a configurable time window; the pattern encodes the hour (one long pulse per three hours, then one short pulse per remaining hour: 7 is long, long, short) | Could |
| S6 | **Quiet Time indicator:** a small icon (a crescent moon) shown only while Quiet Time (Do Not Disturb) is on; on/off, own color, subject to hand avoidance | Must |
| S5 | Optional backlight on a gentle wrist raise (if the system setting doesn't already cover it) | Could |

### 3.3 Complications
| ID | Requirement | Priority |
|----|-------------|----------|
| C1 | **Four complication slots** inside the numerals: top, right, bottom and left, each midway between the center pin and its numeral (12, 3, 6, 9). Defaults: temperature at the top with the current weather as a single icon below it (light filling for pleasant weather; dark for storms, heavy snow, or clouds with a 60% or higher chance of rain), weekday + date on the right, steps at the bottom, and in the left slot only the Quiet Time and low-battery icons, side by side, so it is empty while neither is lit. Heart rate can be chosen for the left slot; the icons then sit below it | Must |
| C2 | **Hand avoidance, subtle only:** only the left and right slots move (up or down, at most 16 px, or as far as clears a hand when the date is on two lines) and the top slot (sideways, at most 28 px) while its text is at most 4 characters; the bottom slot never moves, and the hands may cover it. A slot stays home while the hour and minute hands only graze it, moves the **smallest distance** that clears them (of two equally near spots, the one the hands are moving away from), stays put while that still works, and returns home only once home is clear. It keeps to its side, stepping along; only when no spot on its side is clear (the minute hand catching up with it) does it cross to the other side, the nearest clear spot from home: **readable first**, then still. Small badges move with their text; a badge whose text stays put (a long top text) moves on its own to stay visible. Never swaps slots. Recomputed once per minute; no animation | Must |
| C2a | Coverage measure: the share of the text's ink box (its capitals and digits plus a 2 px margin, not the font's taller text box) inside the hands' outer outlines; a text moves once more than 2 % of that box is covered. Tuning constants in `src/c/core/complications.h`, covered by unit tests and a 12-hour simulation | Must |
| C3 | Complication types: current temperature (+ condition icon), weekday + date, date, weekday, steps (switching to last night's sleep after waking), **heart rate** (with a heart before the number), distance, active calories, watch battery % (always shown, as text), second time zone, sunrise/sunset | Must (temp, date, steps, HR) / Should (rest) |
| C4 | Heart rate only offered on watches with a heart-rate sensor (Pebble Time 2; Pebble Round 2 has none), as a choice, not a default; uses the system's sampling, never forces faster sampling | Must |
| C5 | Weather: °C/°F; cached on the watch; stale data marked; graceful offline | Must |
| C6 | Weather source swappable (phone-side fetch today; Pebble Weather plugin when it is out of preview) | Should |
| C7 | Each complication has its own color; each slot has its own text size, small or medium, and the wide bottom slot also large (default: medium, and small for the date on the right) | Must |
| C8 | **Low-battery sign**, separate from the readings and unobtrusive, at 30% or less and not while charging. One of: a **small upright battery** (default) or **three dots** in the left slot, each in three levels (above 20%, above 10%, 10% or less); or the **last ticks disappear** one by one, from 4 minutes before 12 up to 12 itself, one for every 6% lost, so it is visible in low light too (on Pebble Time 2 this needs the minute track; without it the battery icon shows instead) | Must |
| C12 | **Complications stay short:** at most 6 characters of text (plus an icon); longer readings are cut | Must |
| C13 | **Complication font:** the most legible at this size, Pebble's own Gothic Bold (18 small, 24 medium, 28 large; digits are narrow and need the larger one), drawn for the watch's pixels. The date can stand on **two lines**, weekday over day (default), so that wide weekdays such as MON don't constrain the font | Should |
| C10 | **The Pebble app's complication preferences:** any slot can show one of the readings the user ranked in the Pebble app (Settings → Plugins → Complications, up to five), read from `preferences/complications` on the phone. See ADR 0007 (proposed) | Should |
| C11 | Readings from the phone (weather, plugin readings) are kept on the watch with their age, shown as stale after their validity, and kept across restarts, so the face works without the phone | Must |

### 3.4 Themes
| ID | Requirement | Priority |
|----|-------------|----------|
| T1 | Built-in themes: **Light** (white dial, color accents; the daytime default), **Dark** (black dial; easiest to read in full sun) and **Night** (high-contrast, no color: pure black on a white dial, which reads best in low light and through the phone's red night filter) | Must |
| T2 | Every element's color is overridable on top of a theme | Must |
| T3 | **Save the current look as a named custom theme**; load/rename/delete custom themes | Must |
| T4 | "Reset to defaults" restores the shipped default look | Must |
| T5 | Export/import a theme as a short text code (shareable) | Could |
| T6 | **Automatic theme** (the default), from the ambient light sensor: Light normally; Dark only after several minutes of full sun (the sensor's brightest level), back once it hasn't been there for as long; **Night after prolonged darkness** (its darkest level, for 10 minutes unless set otherwise) **within hours the user sets** (20:00 to 07:00 by default), back after 3 minutes of light. The hours are needed because Pebble Time 2's sensor gives its darkest level in ordinary indoor light too: over two measured days only daylight read any brighter. Without light readings (no Health permission) the hours decide alone. A single fixed theme can be chosen instead | Should |
| T7 | **Red backlight with the Night theme** (on by default; Pebble Time 2, the watch with a color backlight): the face tints the light while it is showing. Menus and notifications keep the system's own color | Should |

### 3.5 Settings
| ID | Requirement | Priority |
|----|-------------|----------|
| G1 | Phone configuration page grouped as: Theme · Numerals · Hands · Signals · Colors (Complications join in M6b) | Must |
| G2 | Color pickers limited to the 64-color Pebble palette, with a sunlight-corrected preview where possible | Should |
| G3 | Settings persist on the watch; the face works fully without the phone | Must |
| G4 | **Live preview** in the settings page: a drawing of the face (round or rect, matching the connected watch) that updates as settings change, before saving | Should |
| G5 | Optional "try on watch": send settings to the watch temporarily; revert if not saved | Could |

## 4. Non-functional requirements
- **Battery:** every default must be low-drain:
  - redraw once per minute; second hand off by default (and when on, limited by time window / battery level);
  - complication layout (hand avoidance) computed once per minute, not per frame; moves are instant, not animated;
  - weather refreshed at most every 30–60 minutes, and only from the phone;
  - health data read on the minute tick or via health events, never polled faster; heart rate uses system sampling;
  - no accelerometer data subscription by default (tap events only, if enabled);
  - vibrations off by default.
  Battery impact of each option is noted in the settings page where it matters.
- **Memory:** fit comfortably within `emery`/`gabbro` app heap; fonts loaded once.
- **Accessibility:** default stroke widths and numeral sizes chosen for low-vision readability; Night theme meets maximum contrast.
- **Privacy:** location used only to work out sunrise and sunset on the phone (kept there, to about 10 km) and to fetch weather; no analytics; no data leaves the phone except the weather request.
- **Store-ready:** screenshots for both platforms, description, changelog, open-source license.

## 5. Defaults
The shipped default look (the "Classic Light" theme). Colors are Pebble palette names; ⚠ = to confirm in the emulator with sunlight-corrected colors.

| Setting | Default |
|---------|---------|
| Background | White |
| Hour markers (1–12) | Black |
| Cardinal markers (12/3/6/9) | Black |
| Marker weight | Thick |
| Hour hand | Black |
| Minute hand | Duke Blue `0x0000AA`; in the Dark theme Very Light Blue `0x5555FF` |
| Second hand | Dark Candy Apple Red `0xAA0000` ⚠, **off** by default |
| Complication colors | Black |
| Complication text size | Medium; the date small |
| Low-battery threshold | 30% |
| Hourly vibration | Off |
| Bluetooth disconnect vibration | Off |
| Backlight on wrist raise | Off |
| Bluetooth center cap | On (open = connected, filled = disconnected) |
| Minute ticks | Rect: off · Round: all |
| Markers | Rect: numerals 1–12 only · Round: numerals 1–12 **and** hour markers |
| Numeral placement | Rect: hugging the screen edges, as large as fits · Round: on a ring inside the bezel (aviator style) |
| Numeral font | Orbitron Bold (LogFace's numerals made from it, ADR 0004) |
| Hands | Standard: solid bars with rounded ends, medium width, slightly soft edges |
| Complications | Top: **current temperature** · Right: weekday + date · Left: Quiet Time and low-battery icons, else empty · Bottom: steps · hand avoidance on (small shifts, never hops or swaps) |
| Low-battery icon | At or below 30%, in the left slot; none while charging (PebbleOS shows its own animation) |
| Quiet Time icon | On, black, as Zz (or a speaker with an x); in the left slot, moving to stay visible |

## 6. Out of scope (v1)
Older platforms (aplite, basalt, chalk, diorite, flint); digital time display; health metrics beyond steps/sleep (see `feature-ideas.md`).
