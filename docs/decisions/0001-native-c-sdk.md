# ADR 0001 — Write the face in C, with PebbleKit JS on the phone

Status: **Proposed**

## Context
In 2026 a Pebble face can be written three ways:
- **C SDK** (`pebble new-project --c`): mature, documented, full Graphics API (paths, antialiasing, custom font resources), best battery control, lots of open-source examples.
- **Alloy** (`--alloy`, JavaScript on the watch, powered by Moddable): new in 2026, supports only `emery` and `gabbro` — exactly our targets — but younger, with fewer examples.
- **Rocky.js**: older JS option, being replaced by Alloy.

## Decision
Use the **C SDK** for the watch face, with **PebbleKit JS** for phone-side work
(configuration page, weather fetch). Keep drawing logic in pure, testable C
functions (geometry, layout, theme resolution) separate from Pebble UI glue.

## Consequences
- + Precise control over redraws and battery; triangle markers and thick hands via `GPath`.
- + Custom fonts bundled as resources.
- − More boilerplate than Alloy; C memory management to learn.
- Revisit if Alloy gains features we need or C becomes the bottleneck.
