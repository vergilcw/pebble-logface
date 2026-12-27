// Node test: the bundled settings page (src/config/index.html) is up to date with its sources,
// and the live preview it carries draws the face. Run with: make test
var page = require('../../scripts/page_parts.js');
var build = require('../../scripts/build_config_page.js');
var settings = require('../../src/pkjs/settings.js');
var LogFacePreview = require('../../src/preview/preview.js');

var failures = 0;
function expectEqual(actual, expected, what) {
  if (JSON.stringify(actual) !== JSON.stringify(expected)) {
    console.log('FAIL ' + what + ': ' + JSON.stringify(actual) + ', expected ' + JSON.stringify(expected));
    failures++;
  }
}

var parts = page.parts();
if (parts.hash !== build.sourceHash()) {
  console.log('FAIL src/config/index.html is out of date with its sources: run scripts/build_preview.sh');
  failures++;
}

function at(image, x, y) { return image.pixels[y * image.width + x]; }

page.load().then(function (preview) {
  var defaults = settings.encode(settings.defaults());
  var rect = preview.render(defaults, {platform: 'emery', theme: 'light', hour: 10, minute: 9, second: 30});
  expectEqual([rect.width, rect.height, rect.round], [200, 228, false], 'Pebble Time 2 size');
  expectEqual(at(rect, 100, 170), 0xFF, 'white dial');
  expectEqual(at(rect, 100, 114), 0xFF, 'open pin at the center');
  expectEqual(at(rect, 105, 114), 0xC0, 'its black ring');
  var list = preview.displayList(defaults, {platform: 'emery', theme: 'light'});
  expectEqual(list.ops.filter(function (o) { return o.kind === 4; }).length, 15, 'digits of 1-12');

  var round = preview.render(settings.encode({themeMode: 'dark', seconds: 'circle', openPin: false}),
                             {platform: 'gabbro', theme: 'dark', hour: 10, minute: 9, second: 30});
  expectEqual([round.width, round.round], [260, true], 'Pebble Round 2 size');
  expectEqual(at(round, 130, 200), 0xF0, 'red second hand pointing at 6');
  expectEqual(at(round, 130, 130), 0xF0, 'pin in the second hand color');
  var rgba = LogFacePreview.toRGBA(round);
  expectEqual(rgba[3], 0, 'outside the round screen is transparent');

  // Complications, and the low battery: ticks gone, or an icon in the left slot.
  var ops = function (s, o) {
    o.platform = 'emery';
    return preview.displayList(settings.encode(s), o).ops;
  };
  var count = function (list, kind) { return list.filter(function (o) { return o.kind === kind; }).length; };
  expectEqual(count(ops({}, {}), 5), 4, 'texts: temperature, weekday, day, steps');
  expectEqual(count(ops({dateStacked: false}, {}), 5), 3, 'texts with the date on one line');
  expectEqual(count(ops({}, {}), 6), 1, 'icons: the weather');
  expectEqual(count(ops({}, {battery: 15, quiet: true}), 6), 3, 'icons: weather, Quiet Time, battery');
  expectEqual(count(ops({}, {}), 1) - count(ops({batteryStyle: 'ticks'}, {battery: 5}), 1), 5, 'ticks gone');

  // Every font has digits at every size, and each digit's bitmap is the size of its box.
  parts.glyphs.fonts.forEach(function (font, i) {
    [font.rect].concat(font.round).forEach(function (digits) {
      digits.forEach(function (d, n) {
        var bytes = Buffer.from(d.bits, 'base64').length;
        if (bytes !== Math.ceil(d.width * d.height / 8)) {
          console.log('FAIL font ' + i + ' digit ' + n + ': bitmap of ' + bytes + ' bytes');
          failures++;
        }
      });
    });
  });

  if (failures) {
    console.log('page: ' + failures + ' failure(s)');
    process.exit(1);
  }
  console.log('page: all tests passed');
}).catch(function (e) {
  console.log('FAIL ' + e);
  process.exit(1);
});
