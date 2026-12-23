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
expect(['sun', 'Sunny', 0], 'sun', false);
expect(['partly_cloudy', 'Partly cloudy', 10], 'partly_cloudy', false);
expect(['cloudy', 'Cloudy', 20], 'cloudy', false);
expect(['light_rain', 'Light rain', 90], 'light_rain', false);
expect(['heavy_rain', 'Heavy rain', 90], 'heavy_rain', true);
expect(['light_snow', 'Light snow', 90], 'light_snow', false);
expect(['heavy_snow', 'Heavy snow', 90], 'heavy_snow', true);
expect(['rain_and_snow', 'Sleet', 40], 'rain_and_snow', false);
expect(['unknown', 'Unknown', undefined], null);
// A high chance of rain darkens the clouds, not a clear sky.
expect(['cloudy', 'Cloudy', 60], 'cloudy', true);
expect(['partly_cloudy', 'Partly cloudy', 80], 'partly_cloudy', true);
expect(['sun', 'Sunny', 80], 'sun', false);
// What the codes leave out, from the words.
expect(['heavy_rain', 'Thunderstorms', 90], 'thunderstorm', true);
expect(['light_rain', 'Light rain, thunder', 40], 'thunderstorm', true);
expect(['cloudy', 'Fog', 0], 'fog', false);
expect(['unknown', 'Windy', 0], 'wind', false);
expect(['partly_cloudy', 'Partly Cloudy/Wind', 0], 'partly_cloudy', false);
expect(['light_snow', 'Light freezing rain', 50], 'rain_and_snow', false);
expect(['partly_cloudy', undefined, undefined], 'partly_cloudy', false);
// A whole reading, as the message for the watch.
function same(got, want) {
  if (JSON.stringify(got) !== JSON.stringify(want)) { console.log('FAIL ' + JSON.stringify(got) + ', expected ' + JSON.stringify(want)); failures++; }
}
same(w.forWatch({properties: {temperature: {numericValue: {value: 71.6, unit: '°F'}}, condition: {shortText: {text: 'Cloudy'}},
                              condition_code: {longText: {text: 'cloudy'}}, precipitation: {numericValue: {value: 70}}}}),
     {TEMPERATURE: 72, WEATHER_ICON: 4, WEATHER_ROUGH: 1});
same(w.forWatch({properties: {temperature: {numericValue: {value: -3}}}}), {TEMPERATURE: -3, WEATHER_ICON: -1, WEATHER_ROUGH: 0});
same(w.forWatch({properties: {}}), null);
same(w.forWatch(undefined), null);
// The same icons in the same order as the watch's.
var header = fs.readFileSync(path.join(__dirname, '../../src/c/core/icons.h'), 'utf8').replace(/\/\/.*/g, '');
var names = header.split('typedef enum {')[1].split('}')[0].split(',').map(function (s) { return s.trim(); });
var from = names.indexOf('LF_ICON_SUN');
var watch = names.slice(from, names.indexOf('LF_ICON_COUNT')).map(function (s) { return s.replace('LF_ICON_', '').toLowerCase(); });
if (JSON.stringify(watch) !== JSON.stringify(w.ICONS)) { console.log('FAIL icon order: ' + watch); failures++; }
if (failures) process.exit(1);
console.log('weather.js: all tests passed');
