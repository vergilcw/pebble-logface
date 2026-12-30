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

var fixture = JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'fixtures', 'settings_v2.json'), 'utf8'));
expectEqual(settings.encode(fixture.settings), fixture.bytes, 'fixture bytes');

var d = settings.encode(settings.defaults());
expectEqual(d.length, 71, 'length');
expectEqual(settings.VERSION, require('../../package.json').version, 'version');
expectEqual(d.slice(0, 4), [76, 2, 0, 5], 'header and theme');
expectEqual(d[9], 0, 'default shape: standard');
// Missing and unknown values fall back to defaults; colors must be opaque palette values.
var odd = settings.encode({handShape: 'trident', colors: {night: {dial: 12, pin: 0xC3}}});
var night = settings.COLOR_OFFSET + 2 * settings.ELEMENTS.length;
expectEqual(odd[9], 0, 'unknown shape');
expectEqual(odd[night], 0, 'non-palette color dropped');
expectEqual(odd[night + settings.ELEMENTS.indexOf('pin')], 0xC3, 'palette color kept');

// The page's copy of the built-in themes matches the watch's (src/c/core/theme.c).
var root = path.join(__dirname, '..', '..', 'src', 'c', 'core');
var argb = {};
fs.readFileSync(path.join(root, 'theme.h'), 'utf8').replace(/#define (LF_ARGB_\w+) (0x[0-9A-F]+)/g,
  function (m, name, value) { argb[name] = parseInt(value, 16); });
var themeC = fs.readFileSync(path.join(root, 'theme.c'), 'utf8');
var elementNames = fs.readFileSync(path.join(root, 'theme.h'), 'utf8').match(/LF_EL_[A-Z_]+(?=,)/g)
  .filter(function (name) { return name !== 'LF_EL_COUNT'; });
expectEqual(elementNames.length, settings.ELEMENTS.length, 'element count');
settings.THEMES.forEach(function (theme) {
  var block = themeC.split('[LF_THEME_' + theme.toUpperCase() + '] = {')[1].split('}')[0];
  elementNames.forEach(function (el, i) {
    var match = block.match(new RegExp('\\[' + el + '\\] = (LF_ARGB_\\w+)'));
    expectEqual(settings.THEME_COLORS[theme][settings.ELEMENTS[i]], match && argb[match[1]],
                theme + ' ' + settings.ELEMENTS[i]);
  });
});

if (failures) {
  console.log('settings.js: ' + failures + ' failure(s)');
  process.exit(1);
}
console.log('settings.js: all tests passed');
