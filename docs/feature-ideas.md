# Feature ideas (backlog, not committed)

Ideas worth considering after v1. Each becomes a GitHub issue labelled `idea` when picked up.

## Aviator / utility
- **GMT / 24-hour hand** for a second time zone (classic pilot-watch complication).
- **Date window** at 3 o'clock (or 6 on round), aviator style.
- **Lume-style hand tips**: high-contrast tip color on hands and the 12 o'clock marker.
- **Triangle at 12** with two dots (classic flieger index) as a marker style.

## Night & accessibility
- **Auto Night theme** on a schedule, at sunset, or during Quiet Time.
- **Sunlight-corrected color preview** in settings (the emulator supports `--sunlight`).
- **Content-size aware** numerals (follow the system text-size setting).

## Complication catalog
Readings a complication slot could show, gathered from existing Pebble faces, other watch
platforms and the Pebble app's plugin sources. **W**: the watch alone (works without the phone);
**P**: a source the Pebble app serves today; **N**: needs a plugin someone would write (or
LogFace's own phone-side code). Short enough for a slot unless noted.

**Time and calendar**
- Weekday + date, date, weekday, month (W)
- ISO week number, day of year, days left in the year, year/day progress as a percentage (W)
- Second time zone or UTC, with its offset (W)
- Countdown to a date ("12d" to a trip or birthday) and "days since" counters (W, from settings)
- Swatch Internet Time (`@524`), Julian date, local sidereal time (W)
- Other calendars: Hijri, Hebrew, Chinese lunar date (W, with tables)
- Next calendar event: time, title, or time until it (P, `calendar/event`)
- Next alarm (N)

**Sun, moon and sky**
- Sunrise / sunset, whichever is next, or the time until it (W, from the phone's location as for
  the Night theme; P via `weather/location`)
- Daylight left, or today's change in day length ("+2m") (W)
- Golden hour / blue hour start (W)
- Moon phase, age or illumination; moonrise / moonset (W)
- Solar noon (W)
- Tides: next high/low (N); aurora Kp index (N); next ISS pass (N)
- Prayer times, Shabbat candle-lighting (W, computed from location)

**Weather** (P, `weather/location`, in the user's units)
- Temperature, feels like, today's high/low
- Condition (as text or icon)
- Chance of rain now or in the next hours; rain amount
- UV index, humidity, wind speed and direction
- Air quality, pollen (N)

**Health and activity** (W, HealthService)
- Steps, step goal %, distance, active calories, total calories, active minutes
- Heart rate (Pebble Time 2), resting heart rate, heart-rate zone
- Last night's sleep, restful sleep
- Time since last moved

**Watch and phone status**
- Watch battery % or icon, charging (W)
- Phone connected / disconnected, Quiet Time (W)
- Phone battery (P, `phone/phone_state`)
- Unread notifications count (P on Android, `notifications/notification`)
- Now playing track (P on Android, `music/track`)
- Compass heading (W on watches with a compass; costly in battery, so unlikely on a face)

**Services and niche data** (N unless noted)
- Blood glucose from a continuous glucose monitor (Nightscout): a long-standing favourite of
  Pebble users
- Stock or currency price (the Stocks demo plugin serves `finance/stock`)
- Next bus or train, commute time, package delivery status
- Home devices: thermostat temperature, door lock, lights (the Hue demo serves `home/*`)
- Task counts from a to-do service (Todoist / TickTick demos)
- Sports scores, flight status
- Water intake, medication reminders, Pomodoro timer

## Data complication ideas
- Sunrise/sunset ticks on the dial edge.
- Battery as a thin arc or a marker that only appears when low.
## Layout
- Allow the same complication in more than one slot (some faces let a slot repeat a type).
- Corner slots on Time 2 by default once more than 4 complications are allowed (hands rarely reach the corners).
- Per-theme accent colors, kept when switching themes.

## Themes & sharing
- Theme export/import as a short code or QR.
- Curated theme gallery in the README.

## Interaction
- Shake / tap (`AccelTapService`) to show complications temporarily (keeps the dial clean).
