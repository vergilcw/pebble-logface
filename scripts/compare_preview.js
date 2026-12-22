#!/usr/bin/env node
// Compares the settings page's preview with emulator screenshots (ADR 0006): renders the default
// look in each theme with the WebAssembly and glyphs inside src/config/index.html, and counts
// the pixels that match screenshots/<theme>/<platform>.png (taken at 10:09:30 by CI or
// scripts/preview.sh). Anti-aliased edges differ by a few hundred pixels, so a match below
// MIN_MATCH means the preview no longer draws what the watch draws.
//   node scripts/compare_preview.js [screenshots dir] [--save out_dir]
'use strict';
var fs = require('fs');
var path = require('path');
var png = require('./png.js');
var page = require('./page_parts.js');
var settings = require('../src/pkjs/settings.js');
var LogFacePreview = require('../src/preview/preview.js');

var MIN_MATCH = 98;
var args = process.argv.slice(2);
var dir = args[0] && args[0] !== '--save' ? args[0] : 'screenshots';
var save = args.indexOf('--save') >= 0 ? args[args.indexOf('--save') + 1] : null;

page.load().then(function (preview) {
  var failed = false, compared = 0;
  ['light', 'dark', 'night'].forEach(function (theme) {
    ['emery', 'gabbro'].forEach(function (platform) {
      var file = path.join(dir, theme, platform + '.png');
      if (!fs.existsSync(file)) return;
      var shot = png.decode(fs.readFileSync(file));
      var image = preview.render(settings.encode({themeMode: theme}),
                                 {platform: platform, theme: theme, hour: 10, minute: 9, second: 30});
      var mine = LogFacePreview.toRGBA(image);
      if (save) {
        fs.mkdirSync(path.join(save, theme), {recursive: true});
        fs.writeFileSync(path.join(save, theme, platform + '.png'), png.encode(image.width, image.height, mine));
      }
      var same = 0, total = image.width * image.height;
      for (var i = 0; i < total; i++) {
        // Outside a round screen both are transparent: compare as black.
        var a = mine[i * 4 + 3] ? [mine[i * 4], mine[i * 4 + 1], mine[i * 4 + 2]] : [0, 0, 0];
        var b = shot.rgba[i * 4 + 3] ? [shot.rgba[i * 4], shot.rgba[i * 4 + 1], shot.rgba[i * 4 + 2]] : [0, 0, 0];
        if (a[0] === b[0] && a[1] === b[1] && a[2] === b[2]) same++;
      }
      var match = 100 * same / total;
      compared++;
      console.log(theme + ' ' + platform + ': ' + match.toFixed(2) + '% of pixels match');
      if (match < MIN_MATCH) failed = true;
    });
  });
  if (!compared) {
    console.log('No screenshots in ' + dir);
    process.exit(1);
  }
  if (failed) {
    console.log('The preview differs from the emulator by more than ' + (100 - MIN_MATCH) + '%.');
    process.exit(1);
  }
}).catch(function (e) {
  console.error(e);
  process.exit(1);
});
