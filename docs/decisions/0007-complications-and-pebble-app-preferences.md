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
2. **Defaults stay explicit** (top temperature, right date, bottom steps, left only the status
   icons), so the face looks the same for everyone out of the box. A one-tap preset on the
   settings page, **"Use my Pebble app complications"**, sets the slots to favourites 1–4 in the
   order **right, bottom, left, top**: the right slot first, then clockwise.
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
6. **Icons.** Small pixel icons drawn by the face itself (`src/c/core/icons.c`), up to two in a
   row below a slot's text or in its place: the current weather below the temperature (see
   below), and the Quiet Time and
   low-battery icons in the left slot, which is empty while neither is lit. A plugin's own icons
   are not used. No charging icon: PebbleOS shows a charging animation.
   *Weather.* `condition_code` has nine values (sun, partly cloudy, cloudy, light and heavy rain,
   light and heavy snow, rain and snow, unknown). The Pebble app files thunderstorms under heavy
   rain, fog under cloudy and wind under unknown, but the condition's text still names them, so
   the phone looks there first (`src/pkjs/weather.js`), adds night versions of the clear and
   partly cloudy icons, and shows none for an unknown condition. In a language without those
   words the code alone decides.
7. **Settings format.** The settings block is version 2: a source byte per slot, the date on one
   or two lines, the text size, and the Quiet Time and low-battery styles. Favorites as a source
   come later, as new source values; the complication color per theme (C7) needs a version 3.
   What the slots show is composed in `src/c/core/readings.c`, shared with the settings page's
   preview.
8. **Permissions.** `usesPermissions` lists Location (sun times, weather) and Health (steps,
   heart rate, light level), both optional and with reasons. Calendar and others are added when a
   reading needs them.

## Consequences
- Weather (M7) shrinks to reading `weather/location`, caching and stale marking.
- Phone readings need the phone; watch readings never do. The settings page should say which is
  which.
- Watchfaces cannot receive touch on either watch, so tapping a complication to open its app is
  not possible.
