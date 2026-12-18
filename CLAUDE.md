# LogFace — agent guide

Analog Pebble watch face for **Pebble Time 2 (`emery`)** and **Pebble Round 2 (`gabbro`)**.

## Read first
- `docs/requirements.md` — what we're building (requirement IDs like D3, T1).
- `docs/decisions/` — architecture decisions (ADRs). Follow them; propose a new ADR to change one.
- `docs/roadmap.md` — current milestone.

## Toolchain
- CLI: `pebble-tool` (Core Devices), installed in a Python venv (system setuptools can't build its `pyqrcode` dependency).
- SDK: `pebble sdk install latest` (downloads from `sdk.repebble.com`).
- Build: `pebble build` → `build/*.pbw`.
- Emulator: `pebble install --emulator emery` (or `gabbro`), `pebble screenshot --emulator gabbro --no-open`.
- Useful emulator controls: `emu-bt-connection`, `emu-battery`, `emu-set-time`, `emu-time-format`, `emu-app-config`, `emu-set-location`, `emu-permission`.

## Conventions
- C99, SDK style (`snake_case`, `s_` prefix for static state).
- Keep geometry, layout and theme resolution in pure functions under `src/c/core/` with no Pebble UI calls, so they can be unit-tested on the host.
- Redraw at most once per minute unless the second hand is enabled.
- Colors only from the 64-color palette; always provide a black-and-white fallback via `PBL_IF_COLOR_ELSE`.
- Every PR: builds for both platforms, updates screenshots if the look changed, references a requirement ID or issue.

## Privacy
Do not commit personal information, chat transcripts or private notes. Documentation in this repo is formal and public.
