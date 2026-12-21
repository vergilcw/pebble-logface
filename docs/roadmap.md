# Roadmap

Each milestone is a small, shippable step. Learning goals are listed so each step teaches one Pebble concept.

| # | Milestone | Learns | Done when |
|---|-----------|--------|-----------|
| M0 ✅ | Toolchain & CI | `pebble` CLI, SDK install, emulator, GitHub Actions | `.pbw` builds in CI for `emery` + `gabbro`; emulator screenshots attached as artifacts |
| M1 ✅ | Static dial | Windows, layers, `update_proc`, `GContext` drawing | Markers, minute ticks and numerals render correctly on both shapes |
| M2 ✅ | Moving hands | `TickTimerService`, trig with `sin_lookup`/`cos_lookup`, `GPath` | Hour/minute (+ optional second) hands; redraw once a minute (7 shapes with solid, hollow and lume fills, widths, outline and halo colors, second hand and the Bluetooth center pin done, ADR 0005) |
| M3 ✅ | Fonts | Resources, custom fonts, `pebble analyze-size` | Font set bundled; memory budget documented (`docs/memory-budget.md`) |
| M4 ✅ | BT center dot & vibes | `ConnectionService`, `vibes_enqueue_custom_pattern`, Quiet Time | Filled/hollow cap; optional disconnect buzz; optional hourly vibration (Quiet Time icon in place; moving it out of the hands' way comes with hand avoidance in M6b) |
| M5 | Settings & themes | AppMessage, persistent storage, custom config page | Light/Dark/Night + per-element overrides persisted on watch |
| M6 | Custom themes & live preview | Config-page local storage, canvas drawing | Save/load/rename/delete themes; reset to defaults; live preview |
| M6b | Complications | Health API, `BatteryStateService`, layout math | Up to 4 slots; date, weekday, steps/sleep, heart rate, low-battery icon; hand avoidance with unit tests |
| M7 | Weather | PebbleKit JS, geolocation, `fetch`, permissions, caching | Temp + icon, units, stale marking, offline behavior |
| M8 | Polish & store | Unobstructed area, sunlight colors, store assets | Store listing, screenshots, changelog, v1.0.0 tag |
| M9 | Plugins | Pebble plugin API (when out of preview) | Weather from the Pebble Weather plugin, Open-Meteo fallback |

## To do (not yet in a milestone)
- **D13, Pebble Time 2 minute ticks:** an option for single-minute ticks between the numerals, without 5-minute markers, dropping any tick that would collide with a numeral (about 4 per corner gap, about 3 along the left and right edges). Natural home: M5 dial settings or M8 polish.
