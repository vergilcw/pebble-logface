// The preview's parts as built into the bundled settings page (src/config/index.html): its
// WebAssembly and glyphs, for tests and tools that check what the page really ships.
'use strict';
var fs = require('fs');
var path = require('path');
var LogFacePreview = require('../src/preview/preview.js');

var PAGE = path.join(__dirname, '..', 'src', 'config', 'index.html');

function parts() {
  var html = fs.readFileSync(PAGE, 'utf8');
  var wasm = /var LF_PREVIEW_WASM = "([A-Za-z0-9+\/=]+)";/.exec(html);
  var glyphs = /var LF_PREVIEW_GLYPHS = (\{.*\});\n/.exec(html);
  if (!wasm || !glyphs) throw new Error('src/config/index.html has no preview parts');
  var hash = /Sources ([0-9a-f]+) -->/.exec(html);
  return {html: html, wasm: Buffer.from(wasm[1], 'base64'), glyphs: JSON.parse(glyphs[1]), hash: hash && hash[1]};
}

function load() {
  var p = parts();
  return LogFacePreview.load(p.wasm, p.glyphs);
}

module.exports = {parts: parts, load: load};
