// Node test: sunrise and sunset on the phone (src/pkjs/sun.js) against published times.
// Run with: make test (or node tests/js/test_sun.js)
var sun = require('../../src/pkjs/sun.js');

var failures = 0;
function hm(minutes) {
  return ('0' + Math.floor(minutes / 60)).slice(-2) + ':' + ('0' + minutes % 60).slice(-2);
}
function expectNear(actual, expected, what) {
  var parts = expected.split(':');
  var want = parseInt(parts[0], 10) * 60 + parseInt(parts[1], 10);
  if (typeof actual !== 'number' || Math.abs(actual - want) > 2) {
    console.log('FAIL ' + what + ': ' + (typeof actual === 'number' ? hm(actual) : actual) + ', expected ' + expected);
    failures++;
  }
}
function expectEqual(actual, expected, what) {
  if (JSON.stringify(actual) !== JSON.stringify(expected)) {
    console.log('FAIL ' + what + ': ' + JSON.stringify(actual) + ', expected ' + JSON.stringify(expected));
    failures++;
  }
}

// Published local times (to the minute), with each place's UTC offset on that date.
var cases = [
  ['London, June solstice', 2024, 6, 21, 51.5074, -0.1278, 60, '04:43', '21:21'],
  ['New York, December solstice', 2024, 12, 21, 40.7128, -74.006, -300, '07:16', '16:32'],
  ['Sydney, December solstice', 2024, 12, 21, -33.8688, 151.2093, 660, '05:41', '20:05'],
];
cases.forEach(function (c) {
  var t = sun.sunTimes(c[1], c[2], c[3], c[4], c[5], c[6]);
  expectNear(t.sunrise, c[7], c[0] + ' sunrise');
  expectNear(t.sunset, c[8], c[0] + ' sunset');
});

// Above the Arctic Circle the sun stays down in December and up in June.
expectEqual(sun.sunTimes(2024, 12, 21, 69.6492, 18.9553, 60), {polar: 'night'}, 'Tromso, December');
expectEqual(sun.sunTimes(2024, 6, 21, 69.6492, 18.9553, 120), {polar: 'day'}, 'Tromso, June');
expectEqual(sun.forWatch({polar: 'day'}), {sunrise: 0, sunset: 1440}, 'polar day for the watch');
expectEqual(sun.forWatch({polar: 'night'}), {sunrise: 1440, sunset: 0}, 'polar night for the watch');

if (failures) {
  console.log('sun.js: ' + failures + ' failure(s)');
  process.exit(1);
}
console.log('sun.js: all tests passed');
