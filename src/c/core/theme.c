#include <stddef.h>
#include "theme.h"

static const uint8_t s_themes[LF_THEME_COUNT][LF_EL_COUNT] = {
  // Light: white dial, black numerals and hour hand, deep blue minute hand, pale lume.
  [LF_THEME_LIGHT] = {
    [LF_EL_DIAL] = LF_ARGB_WHITE,
    [LF_EL_NUMERALS] = LF_ARGB_BLACK,
    [LF_EL_MARKERS] = LF_ARGB_BLACK,
    [LF_EL_TICKS] = LF_ARGB_BLACK,
    [LF_EL_HOUR] = LF_ARGB_BLACK,
    [LF_EL_HOUR_INTERIOR] = LF_ARGB_PASTEL_YELLOW,
    [LF_EL_MINUTE] = LF_ARGB_DUKE_BLUE,
    [LF_EL_MINUTE_INTERIOR] = LF_ARGB_PASTEL_YELLOW,
    [LF_EL_SECOND] = LF_ARGB_DARK_CANDY_APPLE_RED,
    [LF_EL_PIN] = LF_ARGB_BLACK,
    [LF_EL_QUIET] = LF_ARGB_BLACK,
    [LF_EL_CONTRAST] = LF_ARGB_WHITE,
  },
  // Dark: black dial with white numerals and hands, for full sun.
  [LF_THEME_DARK] = {
    [LF_EL_DIAL] = LF_ARGB_BLACK,
    [LF_EL_NUMERALS] = LF_ARGB_WHITE,
    [LF_EL_MARKERS] = LF_ARGB_WHITE,
    [LF_EL_TICKS] = LF_ARGB_LIGHT_GRAY,
    [LF_EL_HOUR] = LF_ARGB_WHITE,
    [LF_EL_HOUR_INTERIOR] = LF_ARGB_PASTEL_YELLOW,
    [LF_EL_MINUTE] = LF_ARGB_VERY_LIGHT_BLUE,
    [LF_EL_MINUTE_INTERIOR] = LF_ARGB_PASTEL_YELLOW,
    [LF_EL_SECOND] = LF_ARGB_RED,
    [LF_EL_PIN] = LF_ARGB_WHITE,
    [LF_EL_QUIET] = LF_ARGB_LIGHT_GRAY,
    [LF_EL_CONTRAST] = LF_ARGB_BLACK,
  },
  // Night: pure black on white, no color, for low light and the phone's red night filter.
  [LF_THEME_NIGHT] = {
    [LF_EL_DIAL] = LF_ARGB_WHITE,
    [LF_EL_NUMERALS] = LF_ARGB_BLACK,
    [LF_EL_MARKERS] = LF_ARGB_BLACK,
    [LF_EL_TICKS] = LF_ARGB_BLACK,
    [LF_EL_HOUR] = LF_ARGB_BLACK,
    [LF_EL_HOUR_INTERIOR] = LF_ARGB_WHITE,
    [LF_EL_MINUTE] = LF_ARGB_BLACK,
    [LF_EL_MINUTE_INTERIOR] = LF_ARGB_WHITE,
    [LF_EL_SECOND] = LF_ARGB_BLACK,
    [LF_EL_PIN] = LF_ARGB_BLACK,
    [LF_EL_QUIET] = LF_ARGB_BLACK,
    [LF_EL_CONTRAST] = LF_ARGB_WHITE,
  },
};

uint8_t lf_theme_color(LfThemeId theme, LfElement element) {
  if ((unsigned)theme >= LF_THEME_COUNT || (unsigned)element >= LF_EL_COUNT) {
    return LF_ARGB_BLACK;
  }
  return s_themes[theme][element];
}

void lf_sun_update(LfSunState *state, LfLightLevel level, uint8_t minutes) {
  if (level == LF_LIGHT_UNKNOWN) {
    return;
  }
  if (minutes < 1) {
    minutes = 1;
  }
  if (level == LF_LIGHT_VERY_LIGHT) {
    state->shade_minutes = 0;
    if (state->sun_minutes < 255) {
      state->sun_minutes++;
    }
    if (state->sun_minutes >= minutes) {
      state->in_sun = true;
    }
  } else {
    state->sun_minutes = 0;
    if (state->shade_minutes < 255) {
      state->shade_minutes++;
    }
    if (state->shade_minutes >= minutes) {
      state->in_sun = false;
    }
  }
}

void lf_dark_update(LfDarkState *state, LfLightLevel level, uint8_t minutes) {
  if (level == LF_LIGHT_VERY_DARK) {
    state->bright_minutes = 0;
    if (state->dark_minutes < 255) {
      state->dark_minutes++;
    }
    if (state->dark_minutes >= (minutes < 1 ? 1 : minutes)) {
      state->in_dark = true;
    }
  } else if (level == LF_LIGHT_LIGHT || level == LF_LIGHT_VERY_LIGHT) {
    state->dark_minutes = 0;
    if (state->bright_minutes < 255) {
      state->bright_minutes++;
    }
    if (state->bright_minutes >= LF_BRIGHT_MINUTES) {
      state->in_dark = false;
    }
  }
}

bool lf_night_theme(const LfDarkState *dark, int minutes_since_reading, bool night_hours) {
  return night_hours && (dark->in_dark || minutes_since_reading >= LF_LIGHT_STALE_MINUTES);
}

bool lf_is_night(int minute_of_day, int sunrise, int sunset, int night_from, int night_to) {
  if (sunrise >= 0 && sunset >= 0 && sunrise != sunset) {
    if (sunrise < sunset) {
      return minute_of_day < sunrise || minute_of_day >= sunset;
    }
    return minute_of_day >= sunset && minute_of_day < sunrise;   // polar or odd time zones
  }
  if (night_from == night_to) {
    return false;
  }
  if (night_from < night_to) {
    return minute_of_day >= night_from && minute_of_day < night_to;
  }
  return minute_of_day >= night_from || minute_of_day < night_to;
}

LfThemeId lf_active_theme(LfThemeMode mode, bool night, const LfSunState *sun) {
  switch (mode) {
    case LF_THEME_MODE_LIGHT: return LF_THEME_LIGHT;
    case LF_THEME_MODE_DARK: return LF_THEME_DARK;
    case LF_THEME_MODE_NIGHT: return LF_THEME_NIGHT;
    default: break;
  }
  if (night) {
    return LF_THEME_NIGHT;
  }
  return sun != NULL && sun->in_sun ? LF_THEME_DARK : LF_THEME_LIGHT;
}
