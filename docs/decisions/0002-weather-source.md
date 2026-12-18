# ADR 0002 — Weather from Open-Meteo now, Pebble Weather plugin later

Status: **Proposed**

## Context
Pebble plugins (headless phone-side apps that serve data such as weather to
faces) are a developer preview with no general-availability date. Faces that
ship today fetch weather themselves via PebbleKit JS. Open-Meteo is free and
needs no API key, which avoids shipping or asking users for a secret.

## Decision
- Fetch weather in PebbleKit JS from Open-Meteo using the phone's location (or a manual location).
- Send a compact message (temperature, condition code, timestamp) to the watch; cache it in persistent storage.
- Put the fetch behind one small "weather provider" module so the Pebble Weather plugin can replace it without touching watch code.

## Consequences
- + No API key, no account, works today.
- + Clean migration path to plugins.
- − Phone-side polling cost; keep the interval at 30–60 min.
