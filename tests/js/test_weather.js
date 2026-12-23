// Node test: the weather icon chosen for what the Pebble app's weather source can say.
var fs = require('fs');
var path = require('path');
var w = require('../../src/pkjs/weather.js');
var failures = 0;
function expect(args, icon, rough) {
  var got = w.weatherIcon.apply(null, args);
  var want = icon ? {icon: icon, rough: rough} : null;
  if (JSON.stringify(got) !== JSON.stringify(want)) {
    console.log('FAIL ' + JSON.stringify(args) + ': ' + JSON.stringify(got) + ', expected ' + JSON.stringify(want));
    failures++;
  }
}
// The app's nine codes.
expect(['sun', 'Sunny', 0, false], 'sun', false);
expect(['sun', 'Clear', 0, true], 'clear_night', false);
expect(['partly_cloudy', 'Partly cloudy', 10, false], 'partly_cloudy', false);
expect(['partly_cloudy', 'Partly cloudy', 10, true], 'partly_cloudy_night', false);
expect(['cloudy', 'Cloudy', 20, false], 'cloudy', false);
expect(['light_rain', 'Light rain', 90, false], 'light_rain', false);
expect(['heavy_rain', 'Heavy rain', 90, false], 'heavy_rain', true);
expect(['light_snow', 'Light snow', 90, false], 'light_snow', false);
expect(['heavy_snow', 'Heavy snow', 90, false], 'heavy_snow', true);
expect(['rain_and_snow', 'Sleet', 40, false], 'rain_and_snow', false);
expect(['unknown', 'Unknown', undefined, false], null);
// A high chance of rain darkens the clouds, not a clear sky.
expect(['cloudy', 'Cloudy', 60, false], 'cloudy', true);
expect(['partly_cloudy', 'Partly cloudy', 80, true], 'partly_cloudy_night', true);
expect(['sun', 'Sunny', 80, false], 'sun', false);
// What the codes leave out, from the words.
expect(['heavy_rain', 'Thunderstorms', 90, false], 'thunderstorm', true);
expect(['light_rain', 'Light rain, thunder', 40, true], 'thunderstorm', true);
expect(['cloudy', 'Fog', 0, false], 'fog', false);
expect(['unknown', 'Windy', 0, false], 'wind', false);
expect(['partly_cloudy', 'Partly Cloudy/Wind', 0, false], 'partly_cloudy', false);
expect(['light_snow', 'Light freezing rain', 50, false], 'rain_and_snow', false);
expect(['partly_cloudy', undefined, undefined, false], 'partly_cloudy', false);
// The same icons in the same order as the watch's.
var header = fs.readFileSync(path.join(__dirname, '../../src/c/core/icons.h'), 'utf8').replace(/\/\/.*/g, '');
var names = header.split('typedef enum {')[1].split('}')[0].split(',').map(function (s) { return s.trim(); });
var from = names.indexOf('LF_ICON_SUN');
var watch = names.slice(from, names.indexOf('LF_ICON_COUNT')).map(function (s) { return s.replace('LF_ICON_', '').toLowerCase(); });
if (JSON.stringify(watch) !== JSON.stringify(w.ICONS)) { console.log('FAIL icon order: ' + watch); failures++; }
if (failures) process.exit(1);
console.log('weather.js: all tests passed');
