# LogFace — agent guide

Analog Pebble watch face for **Pebble Time 2 (`emery`)** and **Pebble Round 2 (`gabbro`)**.

## Read first
- `docs/requirements.md` — what we're building (requirement IDs like D3, T1).
- `docs/decisions/` — architecture decisions (ADRs). Follow them; propose a new ADR to change one.
- `docs/roadmap.md` — current milestone.

## Toolchain
- CLI: `pebble-tool` (Core Devices), installed in a Python venv (system setuptools can't build its `pyqrcode` dependency).
- SDK: `pebble sdk install latest` (downloads from `sdk.repebble.com`).
- Build: `pebble build` → `build/*.pbw`. Host unit tests for `src/c/core/`: `make test`.
- Settings page: edit `src/config/page.html`, then `PYTHON=<pebble venv>/bin/python scripts/build_preview.sh` regenerates the bundled `src/config/index.html` with the live preview (ADR 0006); `make test` fails if it is stale.
- Emulator: `pebble install --emulator emery` (or `gabbro`), `pebble screenshot --emulator gabbro --no-open shot.png`.
- Headless (cloud sessions, CI): add `--vnc` to **every** emulator command (install, screenshot, `emu-*`). The first launch boots the firmware and can take a few minutes.
- Reproducible screenshots: `pebble emu-set-time --emulator <platform> --vnc 10:09:30` before `pebble screenshot`.
- Containers without IPv6: the emulator's phone-side helper (pypkjs) fails to listen ("Address family not supported") and installs get "Connection refused". Local workaround only: in the venv's `pypkjs/runner/websocket.py`, bind `("0.0.0.0", self.port)` instead of `("", self.port)`. GitHub runners don't need this.
- CI: `.github/workflows/build.yml` runs unit tests, builds, and uploads the `.pbw` and emulator screenshots as artifacts.
- SDK docs index: https://developer.repebble.com/llms.txt (append `.md` to any docs URL for Markdown).
- Useful emulator controls: `emu-bt-connection`, `emu-battery`, `emu-set-time`, `emu-time-format`, `emu-app-config`, `emu-set-location`, `emu-permission`.

## Conventions
- C99, SDK style (`snake_case`, `s_` prefix for static state).
- Keep geometry, layout and theme resolution in pure functions under `src/c/core/` with no Pebble UI calls, so they can be unit-tested on the host.
- Redraw at most once per minute unless the second hand is enabled.
- Colors only from the 64-color palette; always provide a black-and-white fallback via `PBL_IF_COLOR_ELSE`.
- Versions: raise the last number for each build that goes to a watch (0.4.1, 0.4.2), and the middle one only for a milestone. Stay below 1.0 until the maintainer approves a 1.0 release. The version stands in `package.json` and `src/pkjs/settings.js`.
- Every PR: builds for both platforms, updates screenshots if the look changed, references a requirement ID or issue.

## Privacy
Do not commit personal information, chat transcripts or private notes. Documentation in this repo is formal and public.
