#include "readings.h"
#include "icons.h"

#define LF_WEEKDAY_CHARS 3

static char *prv_text(char *out, const char *text) {
  while (*text) {
    *out++ = *text++;
  }
  *out = '\0';
  return out;
}

static char *prv_number(char *out, int32_t value) {
  char digits[12];
  int n = 0;
  if (value < 0) {
    *out++ = '-';
    value = -value;
  }
  do {
    digits[n++] = (char)('0' + value % 10);
    value /= 10;
  } while (value);
  while (n) {
    *out++ = digits[--n];
  }
  *out = '\0';
  return out;
}

// 4512 as "4,512"; from 100,000 as "100k", to stay within six characters (C12).
static void prv_steps(char *out, int32_t steps) {
  if (steps >= 100000) {
    prv_text(prv_number(out, steps / 1000), "k");
  } else if (steps >= 1000) {
    out = prv_text(prv_number(out, steps / 1000), ",");
    for (int32_t unit = 100, rest = steps % 1000; unit; unit /= 10) {
      *out++ = (char)('0' + rest / unit % 10);
    }
    *out = '\0';
  } else {
    prv_number(out, steps);
  }
}

// The weekday's first three characters (UTF-8), in capitals.
static char *prv_weekday(char *out, const char *name) {
  int chars = 0;
  for (; *name; name++) {
    if (((unsigned char)*name & 0xC0) != 0x80 && ++chars > LF_WEEKDAY_CHARS) {
      break;
    }
    *out++ = *name >= 'a' && *name <= 'z' ? (char)(*name - 'a' + 'A') : *name;
  }
  *out = '\0';
  return out;
}

static LfIcon prv_weather_icon(const LfReadings *r) {
  if (r->night && r->weather == LF_ICON_SUN) {
    return LF_ICON_CLEAR_NIGHT;
  }
  if (r->night && r->weather == LF_ICON_PARTLY_CLOUDY) {
    return LF_ICON_PARTLY_CLOUDY_NIGHT;
  }
  return (LfIcon)r->weather;
}

void lf_compose(const LfSettings *s, bool round, const LfReadings *r, LfComplications *out) {
  out->rough_weather = r->rough_weather;
  out->missing_ticks = 0;
  for (int slot = 0; slot < LF_SLOT_COUNT; slot++) {
    char *text = out->text[slot];
    text[0] = out->below[slot][0] = '\0';
    out->icon[slot] = LF_ICON_NONE;
    // Digits are narrow and need the larger size; the date's capitals read well without it.
    out->large[slot] = s->source[slot] != LF_SOURCE_DATE || s->large_text;
    for (int i = 0; i < LF_BADGES; i++) {
      out->badge[slot][i] = LF_ICON_NONE;
    }
    switch ((LfSource)s->source[slot]) {
      case LF_SOURCE_TEMPERATURE:
        if (r->temperature != LF_NO_READING) {
          prv_text(prv_number(text, r->temperature), "\u00b0");
          out->badge[slot][0] = prv_weather_icon(r);
        }
        break;
      case LF_SOURCE_DATE:
        text = prv_weekday(text, r->weekday);
        if (s->date_stacked) {
          prv_number(out->below[slot], r->day);
        } else {
          prv_number(prv_text(text, " "), r->day);
        }
        break;
      case LF_SOURCE_STEPS:
        if (r->steps >= 0) {
          prv_steps(text, r->steps);
        }
        break;
      case LF_SOURCE_HEART:
        if (r->heart_rate != LF_NO_READING) {
          prv_number(text, r->heart_rate);
          out->icon[slot] = LF_ICON_HEART;
        }
        break;
      case LF_SOURCE_BATTERY:
        prv_text(prv_number(text, r->battery), "%");
        break;
      default:
        break;
    }
  }
  if (s->quiet_icon && r->quiet_time) {
    out->badge[LF_SLOT_LEFT][1] = s->quiet_style ? LF_ICON_QUIET_MUTE : LF_ICON_QUIET_ZZ;
  }
  // Low battery, but not while charging: the system shows its own charging animation.
  if (!r->plugged) {
    if (s->battery_style == LF_BATTERY_TICKS && (round || s->track)) {
      out->missing_ticks = (uint8_t)lf_battery_ticks(r->battery);
    } else {
      // Without ticks to take away, the ticks style falls back to the upright battery.
      const LfBatteryStyle style = s->battery_style == LF_BATTERY_DOTS ? LF_BATTERY_DOTS : LF_BATTERY_UPRIGHT;
      out->badge[LF_SLOT_LEFT][2] = lf_battery_icon(style, r->battery);
    }
  }
}

LfReadings lf_sample_readings(void) {
  return (LfReadings){.weekday = "Wed", .day = 23, .steps = 4512, .heart_rate = 68, .temperature = 72,
                      .weather = LF_ICON_PARTLY_CLOUDY, .battery = 80};
}
