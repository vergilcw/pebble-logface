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
  expectEqual(at(rect, 100, 114), 0xC0, 'black pin at the center');
  var list = preview.displayList(defaults, {platform: 'emery', theme: 'light'});
  expectEqual(list.ops.filter(function (o) { return o.kind === 5; }).length, 15, 'digits of 1-12');

  var round = preview.render(settings.encode({themeMode: 'dark', seconds: 'circle'}),
                             {platform: 'gabbro', theme: 'dark', hour: 10, minute: 9, second: 30});
  expectEqual([round.width, round.round], [260, true], 'Pebble Round 2 size');
  expectEqual(at(round, 130, 200), 0xF0, 'red second hand pointing at 6');
  expectEqual(at(round, 130, 130), 0xF0, 'pin in the second hand color');
  var rgba = LogFacePreview.toRGBA(round);
  expectEqual(rgba[3], 0, 'outside the round screen is transparent');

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
