// Which weather icon the watch shows, and whether it is filled light (pleasant) or dark (storms,
// or rain likely), from the Pebble app's weather source (`weather/location`).
//
// `condition_code` has nine values. The app files storms under heavy_rain, fog under cloudy and
// wind under unknown, but `condition` still says so in words, so those are looked for first; in a
// language without these words the code alone decides.

// In the order of the weather icons in src/c/core/icons.h.
var ICONS = ['sun', 'clear_night', 'partly_cloudy', 'partly_cloudy_night', 'cloudy', 'fog', 'wind',
             'light_rain', 'heavy_rain', 'thunderstorm', 'light_snow', 'heavy_snow', 'rain_and_snow'];
var RAIN_LIKELY = 60;    // percent; what forecasters call "likely"
var ROUGH = ['heavy_rain', 'thunderstorm', 'heavy_snow'];
var ALWAYS_LIGHT = ['sun', 'clear_night', 'light_rain', 'light_snow'];

var WORDS = [
  [/thunder|t-?storm|lightning|tornado|hurricane|tropical storm/i, 'thunderstorm', /./],
  [/fog|mist|haze|smok|dust/i, 'fog', /^(cloudy|partly_cloudy|unknown)$/],
  [/wind|breez|gale|bluster/i, 'wind', /^unknown$/],
  [/sleet|hail|wintry|freezing|ice pellets/i, 'rain_and_snow', /rain|snow|unknown/],
];

// code: condition_code; text: the condition in words; chance: of rain, in percent, or undefined;
// night: whether the sun is down. Returns {icon, rough}, or null when there is nothing to show.
function weatherIcon(code, text, chance, night) {
  var icon = code;
  for (var i = 0; i < WORDS.length; i++) {
    if (WORDS[i][0].test(text || '') && WORDS[i][2].test(code || 'unknown')) {
      icon = WORDS[i][1];
      break;
    }
  }
  if (night && icon === 'sun') icon = 'clear_night';
  if (night && icon === 'partly_cloudy') icon = 'partly_cloudy_night';
  if (ICONS.indexOf(icon) < 0) return null;
  var rough = ROUGH.indexOf(icon) >= 0 || (chance >= RAIN_LIKELY && ALWAYS_LIGHT.indexOf(icon) < 0);
  return {icon: icon, rough: rough};
}

module.exports = {ICONS: ICONS, weatherIcon: weatherIcon};
