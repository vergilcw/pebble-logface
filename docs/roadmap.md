# Roadmap

Each milestone is a small, shippable step. Learning goals are listed so each step teaches one Pebble concept.

| # | Milestone | Learns | Done when |
|---|-----------|--------|-----------|
| M0 ✅ | Toolchain & CI | `pebble` CLI, SDK install, emulator, GitHub Actions | `.pbw` builds in CI for `emery` + `gabbro`; emulator screenshots attached as artifacts |
| M1 ✅ | Static dial | Windows, layers, `update_proc`, `GContext` drawing | Markers, minute ticks and numerals render correctly on both shapes |
| M2 ✅ | Moving hands | `TickTimerService`, trig with `sin_lookup`/`cos_lookup`, `GPath` | Hour/minute (+ optional second) hands; redraw once a minute (7 shapes with solid, hollow and lume fills, widths, outline and halo colors, second hand and the Bluetooth center pin done, ADR 0005) |
| M3 ✅ | Fonts | Resources, custom fonts, `pebble analyze-size` | Font set bundled; memory budget documented (`docs/memory-budget.md`) |
| M4 ✅ | BT center dot & vibes | `ConnectionService`, `vibes_enqueue_custom_pattern`, Quiet Time | Filled/hollow cap; optional disconnect buzz; optional hourly vibration (Quiet Time icon in place; moving it out of the hands' way comes with hand avoidance in M6b) |
| M5 ✅ | Settings & themes | AppMessage, persistent storage, custom config page | Light/Dark/Night + per-element overrides persisted on watch (automatic switching with phone-computed sunset and sunrise; settings page bundled in the app, ADR 0003) |
| M6 ✅ | Custom themes & live preview | Config-page local storage, canvas drawing | Saved looks with share codes and reset (T3–T5); live preview drawn by the watch's own face code compiled to WebAssembly, checked against the emulator in CI (G4, ADR 0006) |
| M6b | Complications | Health API, `BatteryStateService`, layout math | Up to 4 slots; date, weekday, steps/sleep, heart rate, low-battery icon; hand avoidance with unit tests (in place, with settings; open: sleep, distance and other readings, favorites from the Pebble app, own colors) |
| M6c | Dial markers | Paths, lume fills, layout around numerals | Pebble Time 2 minute track (D13); on Pebble Round 2, hour marker styles: batons, lume rectangles, dots, triangles (D14); a distinct noon marker and emphasized cardinals (D15), drawn from pilot and diver dial conventions in LogFace's own shapes |
| M7 | Weather | PebbleKit JS, geolocation, `fetch`, permissions, caching | Temp + icon, units, stale marking, offline behavior (in place: the Pebble app's weather source, kept on the watch and hidden after 3 hours without news) |
| M8 | Polish & store | Unobstructed area, sunlight colors, store assets | Store listing, screenshots, changelog, v1.0.0 tag once the maintainer approves it |
| M9 | Plugins | Pebble plugin API (when out of preview) | Weather from the Pebble Weather plugin, Open-Meteo fallback |

## To do (not yet in a milestone)
- **Telling a dark room from a lit one (T6):** apps get four light levels only, and Pebble Time 2 reports the darkest in lit rooms too. Look for a finer reading in later SDKs, or ask for one.
- **Dark in real sun (T6):** check on a real watch that the Dark look comes on only in full sun and not in a brightly lit room (the Health service's brightest ambient level), and tune the default of 5 minutes if needed.
- **Numerals along an inscribed shape:** align the numerals to a circle or rectangle inscribed in the dial, instead of placing each on its own.
- **Weather icon under the temperature's visual center:** the degree sign is small and high, so an icon centered on the whole text looks off to the right.
- **Pebble app favorites (C10):** let slots follow the readings ranked in the Pebble app (ADR 0007).
