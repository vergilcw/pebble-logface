# LogFace

[![Build](https://github.com/vergilcw/pebble-logface/actions/workflows/build.yml/badge.svg)](https://github.com/vergilcw/pebble-logface/actions/workflows/build.yml)

A clean, large, legible analog watch face for **Pebble Time 2** and **Pebble Round 2**, with every element's color customizable, built-in Light / Dark / Night themes, savable custom themes and a weather complication.

> Status: early development. See the [roadmap](docs/roadmap.md).

## Features (planned for v1)
- Hour/minute hands, optional second hand
- Hour markers: lines, dots, triangles or numerals; optional minute ticks
- Choice of legible, openly licensed fonts
- Bluetooth status shown as the center cap (filled = connected, hollow = disconnected)
- Weather: temperature and condition (Open-Meteo, no account needed)
- Themes: Light, Dark, Night (high contrast, no color), plus your own saved themes

## Build
```bash
python3 -m venv .venv && . .venv/bin/activate
pip install uv pebble-tool
pebble sdk install latest
make test                          # host unit tests
pebble build
pebble install --emulator gabbro   # or emery (add --vnc when headless)
```
To install on a watch, open `build/pebble-logface.pbw` (or the `logface-pbw` artifact of a CI run,
unzipped) on the phone with the Pebble app.

Or open the repo in GitHub Codespaces: the dev container installs everything.

Every push runs CI, which uploads the built `.pbw` and emulator screenshots of both watches in each look (Light, Dark, Night) as workflow artifacts.

## Docs
- [Requirements](docs/requirements.md)
- [Architecture decisions](docs/decisions/)
- [Feature ideas](docs/feature-ideas.md)
- [Contributing](CONTRIBUTING.md)
