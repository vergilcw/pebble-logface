// Node test: the phone-side settings encoder writes the bytes the watch expects.
// Run with: make test (or node tests/js/test_settings.js)
var fs = require('fs');
var path = require('path');
var settings = require('../../src/pkjs/settings.js');

var failures = 0;
function expectEqual(actual, expected, what) {
  if (JSON.stringify(actual) !== JSON.stringify(expected)) {
    console.log('FAIL ' + what + ': ' + JSON.stringify(actual) + ', expected ' + JSON.stringify(expected));
    failures++;
  }
}

var fixture = JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'fixtures', 'settings_v1.json'), 'utf8'));
expectEqual(settings.encode(fixture.settings), fixture.bytes, 'fixture bytes');

var d = settings.encode(settings.defaults());
expectEqual(d.length, 34, 'length');
expectEqual(d.slice(0, 4), [76, 1, 0, 5], 'header and theme');
expectEqual(d[9], 1, 'default shape: paddle');
// Missing and unknown values fall back to defaults; colors must be opaque palette values.
var odd = settings.encode({handShape: 'trident', colors: {dial: 12, pin: 0xC3}});
expectEqual(odd[9], 1, 'unknown shape');
expectEqual(odd[22], 0, 'non-palette color dropped');
expectEqual(odd[22 + settings.ELEMENTS.indexOf('pin')], 0xC3, 'palette color kept');

if (failures) {
  console.log('settings.js: ' + failures + ' failure(s)');
  process.exit(1);
}
console.log('settings.js: all tests passed');
