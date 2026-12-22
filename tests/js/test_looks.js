// Node test: saved looks and their share codes (src/pkjs/looks.js).
// Run with: make test (or node tests/js/test_looks.js)
var fs = require('fs');
var path = require('path');
var settings = require('../../src/pkjs/settings.js');
var looks = require('../../src/pkjs/looks.js');

var failures = 0;
function expectEqual(actual, expected, what) {
  if (JSON.stringify(actual) !== JSON.stringify(expected)) {
    console.log('FAIL ' + what + ': ' + JSON.stringify(actual) + ', expected ' + JSON.stringify(expected));
    failures++;
  }
}

var fixture = JSON.parse(fs.readFileSync(path.join(__dirname, '..', 'fixtures', 'settings_v1.json'), 'utf8'));
var s = settings.complete(fixture.settings);

// A look carries the appearance only.
var look = looks.appearance(s);
expectEqual(Object.keys(look).sort(), looks.APPEARANCE.concat(['colors']).sort(), 'appearance keys');
expectEqual(look.handShape, 'sword', 'appearance value');

// Applying a look changes the appearance and nothing else.
var applied = looks.apply(settings.defaults(), look);
expectEqual(applied.handShape, 'sword', 'applied shape');
expectEqual(applied.colors, s.colors, 'applied colors');
expectEqual(applied.themeMode, 'auto', 'theme mode kept');
expectEqual(applied.vibeHourly, false, 'signals kept');

// Codes round-trip and are short.
var code = looks.toCode(look);
expectEqual(code.indexOf('LF1-'), 0, 'code prefix');
expectEqual(looks.fromCode(code), look, 'code round trip');
expectEqual(code.length <= 40, true, 'short code (' + code.length + ' characters)');
expectEqual(looks.fromCode(looks.toCode(settings.defaults())), looks.appearance(settings.defaults()), 'default look');
expectEqual(looks.fromCode('  ' + code + '\n'), look, 'pasted with spaces');
expectEqual(looks.fromCode('hello'), null, 'not a code');
expectEqual(looks.fromCode(code.slice(0, -2)), null, 'truncated code');
expectEqual(looks.fromCode('LF1-!!!'), null, 'bad characters');

// The saved list.
var list = looks.saveLook([], ' Field  day ', look).list;
expectEqual(list[0].name, 'Field day', 'name tidied');
list = looks.saveLook(list, 'Evening', settings.defaults()).list;
expectEqual(list.map(function (l) { return l.name; }), ['Evening', 'Field day'], 'newest first');
list = looks.saveLook(list, 'field DAY', settings.defaults()).list;
expectEqual(list.length, 2, 'same name replaces');
expectEqual(looks.saveLook(list, '   ', look).error !== undefined, true, 'empty name refused');
expectEqual(looks.renameLook(list, 'Evening', 'field day').error !== undefined, true, 'rename clash refused');
list = looks.renameLook(list, 'Evening', 'Dusk').list;
expectEqual(list[1].name, 'Dusk', 'renamed in place');
list = looks.deleteLook(list, 'Dusk').list;
expectEqual(list.length, 1, 'deleted');

if (failures) {
  console.log('looks.js: ' + failures + ' failure(s)');
  process.exit(1);
}
console.log('looks.js: all tests passed');
