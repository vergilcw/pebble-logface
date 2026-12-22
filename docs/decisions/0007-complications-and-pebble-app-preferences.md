# ADR 0007 — Complications and the Pebble app's complication preferences

Status: **Proposed** (M6b). The slots and hand avoidance are built; the data sources below are
proposed.

## Context
- LogFace has four complication slots (C1): temperature at the top, weekday and date on the
  right, heart rate on the left, steps at the bottom. Their hand avoidance is subtle by design
  (C2): only the side slots and a short top text move, a few pixels, never across.
- Since the Pebble mobile app 2.0, users rank up to five favourite readings in the app
  (Settings → Plugins → Complications), for example phone battery, then the temperature at their
  first weather location, then their next calendar event. Any watchface can read the list as
  the `preferences/complications` source and show the first N in its N slots with no setup of
  its own ([Using and Writing Plugins](https://developer.repebble.com/guides/plugins/preview.md)).
- What that means in practice:
  - The readings are **plugin sources on the phone** (weather, calendar, phone battery, music,
    notifications, stocks, home devices, …). There is no watch-side API yet (planned), so a
    face gets them through its PebbleKit JS and AppMessage, and only while the phone is
    connected.
  - The watch's **own readings are not in that list**: date, steps, heart rate, sleep,
    distance and watch battery come from the watch itself (HealthService, BatteryStateService).
    The list complements them; it cannot replace them.
  - A reading is offered in **shapes**: `shortText` (up to about 7 characters), `longText`,
    `numericValue` (with unit and range), `timestamp`, `boolean`, and optional `icon` and `image`
    bitmaps. Entries refer to an instance by position and may need a permission (calendar needs
    Calendar, weather needs Location); a face skips an entry it can't read.
  - The list is **global**, shared by every face: when the user reorders it in the app, faces
    that follow it change without their own settings being touched.
- Weather is now itself a plugin source (`weather/location`, from the user's chosen provider, in
  their units), so LogFace no longer needs its own weather fetch (ADR 0002's plan).

## Proposal
1. **Each slot has a source**, chosen on the settings page:
   - a *watch reading*: weekday + date, date, steps, heart rate, watch battery % (text), distance, active
     calories, sleep, and later ones from the list in the M6b notes (week number, moon phase,
     second time zone, sunrise/sunset, …);
   - a *phone reading* by name: temperature (and other weather properties), phone battery, next
     calendar event — read from the plugin sources directly;
   - **"Pebble app favourite N"** (1–5): whatever the user ranked N-th in the Pebble app, using
     its `shortText`.
   - Off.
2. **Defaults stay explicit** (top temperature, right date, left heart rate or watch battery,
   bottom steps), so the face looks the same for everyone out of the box. A one-tap preset on the
   settings page, **"Use my Pebble app complications"**, sets the slots to favourites 1–4 in the
   order **right, left, top, bottom**: the side slots always stay legible, the top only while its
   text is short, and the bottom may be covered, so the reading the user ranked first gets the
   most legible slot. (Open question below.)
3. **The phone does the reading, the watch the drawing.** PebbleKit JS subscribes to
   `preferences/complications` and to every source a slot uses, and sends each slot's text to the
   watch (one AppMessage key per update: slot, validity, up to 15 bytes of UTF-8 limited to the
   complication font's characters). The watch keeps the last text of each slot in persistent
   storage with its time, so the face shows it after a restart or while the phone is away, and
   marks it stale after its validity (C11). A favourite that can't be read leaves its slot
   blank. Texts longer than 6 characters are cut (C12); plugins promise about 7.
4. **The text decides the movement, not the source.** Hand avoidance works on whatever text a
   slot shows, so favourites need no special case; a favourite in the top slot moves only while
   its text is at most 4 characters ("72°F" moves, "-10°C" stays put, its Quiet Time moon still
   dodging on its own).
5. **Font.** Complication text needs a narrow face (C13): Gothic 18 Bold's capitals make
   "MON 22" crowd the side slots. Candidates from Pebble's built-in fonts (no memory cost) and
   bundled open fonts (a few KB each, with only letters, digits and "°%:,.-+/") were compared at
   the same capital height for the owner to choose; the chosen ones are rendered for the
   settings page's preview as the numeral fonts are (ADR 0006).
6. **Icons and the fifth indicator.** Small pixel icons drawn by the face itself
   (`src/c/core/icons.c`): a heart before a heart rate, the Quiet Time moon below the top slot's
   text, and the low-battery icon (C8) in Pebble Time 2's top-right corner or below Pebble
   Round 2's left slot, hidden while a slot shows the battery as text.
7. **Settings format.** The settings block moves to version 2: a source byte per slot, the
   complication color per theme (C7) and the text size.
8. **Permissions.** `usesPermissions` keeps Location (sun times, weather) and adds Calendar as
   optional, with reasons; other favourites ask when first read.

## Open questions for the owner
- The preset's slot order (right, left, top, bottom), or top first because it is read first.
- Whether favourites should also fill a slot whose own reading is unavailable (for example the
  left slot on Pebble Round 2, which has no heart-rate sensor), instead of the watch battery.
- Icons: a plugin can send a small monochrome icon (a weather condition, a calendar mark);
  showing icons beside the text needs room the side slots don't have on Pebble Time 2.

## Consequences
- Weather (M7) shrinks to reading `weather/location`, caching and stale marking.
- Phone readings need the phone; watch readings never do. The settings page should say which is
  which.
- Watchfaces cannot receive touch on either watch, so tapping a complication to open its app is
  not possible.
