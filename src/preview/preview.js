// The settings page's live preview (ADR 0006): the watch's own face code (src/c/core, compiled to
// WebAssembly from src/preview/face_wasm.c) builds the display list, and this file draws it into
// a pixel buffer at the watch's resolution, in the watch's 64 colors. Runs in the page and in
// Node (tests, scripts), with no other dependencies.
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.LogFacePreview = factory();
})(this, function () {
  'use strict';

  // Pebble Round 2's visible area: pixels skipped at each end of the top half's rows (the bottom
  // half mirrors it), from pebble-tool's screenshot code (MIT licence).
  var ROUND_SKIP = [119,110,105,100,96,93,89,86,84,81,79,77,74,72,70,68,67,65,63,62,60,58,57,55,54,53,51,50,49,48,46,45,44,43,42,41,40,39,38,37,36,35,34,33,32,31,30,30,29,28,27,26,26,25,24,23,23,22,21,21,20,20,19,18,18,17,17,16,15,15,14,14,13,13,12,12,12,11,11,10,10,9,9,9,8,8,7,7,7,6,6,6,6,5,5,5,4,4,4,4,3,3,3,3,3,2,2,2,2,2,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0];

  var PLATFORMS = {
    emery: {w: 200, h: 228, round: false},
    gabbro: {w: 260, h: 260, round: true}
  };
  var THEMES = {light: 0, dark: 1, night: 2};
  var OP = {RECT: 0, LINE: 1, POLYGON: 2, OUTLINE: 3, CIRCLE: 4, DIGIT: 5, TEXT: 6, ICON: 7};
  var SLOTS = ['top', 'right', 'bottom', 'left'];
  var TRIG_MAX_ANGLE = 0x10000, TRIG_MAX_RATIO = 0xffff;
  // How each of the 64 colors looks on the watch's reflective display: pebble-tool's screenshot
  // color correction (github.com/coredevices/pebble-tool, MIT licence), as RRGGBB by palette index.
  var DISPLAY = ('000000001e410043870068ca2b4a2c27514f16638d007dce5e98605c9b7257a5a24cb4db8ee3918ee69e8aebc084f5f1'
    + '4a161b48274840488a2f6bcc564e365454544f67904180d0759a64759d7671a6a469b5dd9ee5949de7a09becc295f6f2'
    + '99353f983e5a9556948f74d29d5b4d9d60649a70999587d5afa072aea382abababa7bae2c9e89dc9eaa7c7f0c8c3f9f7'
    + 'e35462e25874e16aa3de83dce66e6be6727ce37fa7e194dff1aa86f1ad93efb5b8ecc3ebffeeabfff1b5fff6d3ffffff');

  function trig(fn) {
    return function (angle) { return Math.round(fn(angle * 2 * Math.PI / TRIG_MAX_ANGLE) * TRIG_MAX_RATIO); };
  }

  function decodeBits(b64, count) {
    var bin = typeof atob === 'function' ? atob(b64) : Buffer.from(b64, 'base64').toString('binary');
    var bits = new Uint8Array(count);
    for (var i = 0; i < count; i++) bits[i] = (bin.charCodeAt(i >> 3) >> (7 - (i & 7))) & 1;
    return bits;
  }

  // Loads the face module; resolves to a preview with displayList() and render().
  function load(wasmBytes, glyphData) {
    var env = {lf_sin: trig(Math.sin), lf_cos: trig(Math.cos)};
    return WebAssembly.instantiate(wasmBytes, {env: env}).then(function (result) {
      return new Preview(result.instance.exports, glyphData);
    });
  }

  function Preview(exports, glyphData) {
    this.x = exports;
    this.fonts = glyphData.fonts;
    this.glyphCache = {};
  }

  // The digits of a font at a platform's size: metrics and bitmaps.
  Preview.prototype.glyphs = function (font, platform, roundSize) {
    var key = font + ':' + platform + ':' + roundSize;
    if (!this.glyphCache[key]) {
      var f = this.fonts[font] || this.fonts[0];
      var digits = platform === 'gabbro' ? f.round[Math.min(roundSize, f.round.length - 1)] : f.rect;
      this.glyphCache[key] = digits.map(function (d) {
        return {left: d.left, width: d.width, advance: d.advance, top: d.top, height: d.height,
                bits: decodeBits(d.bits, d.width * d.height)};
      });
    }
    return this.glyphCache[key];
  };

  // The face's display list for settings bytes (src/pkjs/settings.js encode()) and a moment.
  // options: platform ('emery'|'gabbro'), theme ('light'|'dark'|'night'), hour, minute, second,
  // connected, antialias; track (Pebble Time 2's minute track); comps: {font: {inkTop,
  // inkHeight, height, glyphs: {character: metrics and bits as for digits}}, and per slot (top,
  // right, bottom, left) {text, icon, badges: [LfIcon, LfIcon]}, corner, lowTicks, lowDot, roughWeather};
  // warmup: minutes to play before the moment, so hand avoidance is where it would be on a watch.
  Preview.prototype.displayList = function (bytes, options) {
    var o = options || {}, x = this.x;
    var screen = PLATFORMS[o.platform] || PLATFORMS.emery;
    var mem = new Uint8Array(x.memory.buffer);
    var size = x.lf_preview_settings_size();
    mem.set(bytes.slice(0, size), x.lf_preview_settings_buffer());
    // The font named in the settings (byte 6) and the Round 2 size (byte 7).
    var font = bytes[6] < this.fonts.length ? bytes[6] : 0;
    var glyphs = this.glyphs(font, o.platform, bytes[7]);
    var gp = x.lf_preview_digits_buffer(), gs = x.lf_preview_glyph_size();
    var view = new DataView(x.memory.buffer);
    glyphs.forEach(function (g, i) {
      view.setInt8(gp + i * gs, g.left);
      view.setUint8(gp + i * gs + 1, g.width);
      view.setUint8(gp + i * gs + 2, g.advance);
      view.setInt8(gp + i * gs + 3, g.top);
      view.setUint8(gp + i * gs + 4, g.height);
    });
    this.setComplications(o.comps, o.track || 0);
    var hour = o.hour === undefined ? 10 : o.hour, minute = o.minute === undefined ? 9 : o.minute;
    var count = 0, warmup = o.comps ? o.warmup || 0 : 0;
    for (var back = warmup; back >= 0; back--) {
      var t = (hour * 60 + minute - back + 1440) % 1440;
      count = x.lf_preview_draw(screen.w, screen.h, screen.round ? 1 : 0, THEMES[o.theme] || 0, this.fonts.length,
                                Math.floor(t / 60), t % 60, o.second || 0, o.connected === false ? 0 : 1,
                                o.antialias === false ? 0 : 1);
    }
    if (count < 0) throw new Error('settings bytes not accepted');
    view = new DataView(x.memory.buffer);
    var opsAt = x.lf_preview_ops(), os = x.lf_preview_op_size(), ptsAt = x.lf_preview_points();
    var ops = [];
    for (var i = 0; i < count; i++) {
      var at = opsAt + i * os;
      var op = {kind: view.getUint8(at), color: view.getUint8(at + 1), width: view.getUint8(at + 2),
                points: [], value: view.getInt16(at + 6, true)};
      var n = view.getUint8(at + 3), first = view.getUint16(at + 4, true);
      for (var j = 0; j < n; j++) {
        op.points.push([view.getInt16(ptsAt + (first + j) * 4, true), view.getInt16(ptsAt + (first + j) * 4 + 2, true)]);
      }
      ops.push(op);
    }
    return {width: screen.w, height: screen.h, round: screen.round, ops: ops, glyphs: glyphs};
  };

  // Hands the complications to the face code: texts, their measured sizes, and icons.
  Preview.prototype.setComplications = function (comps, track) {
    var x = this.x;
    x.lf_preview_clear_comps();
    this.texts = [];
    var font = comps && comps.font;
    x.lf_preview_set_dial(font ? font.inkTop : 0, font ? font.inkHeight : 0, (comps && comps.corner) || 0,
                          (comps && comps.lowTicks) || 0, comps && comps.lowDot ? 1 : 0, track ? 1 : 0, comps && comps.roughWeather ? 1 : 0);
    if (!comps) return;
    var self = this;
    SLOTS.forEach(function (name, slot) {
      var c = comps[name] || {}, text = c.text || '', width = 0;
      var bytes = new TextEncoder().encode(text);
      var mem = new Uint8Array(x.memory.buffer);
      var at = x.lf_preview_text_buffer(slot);
      mem.set(bytes.slice(0, 15), at);
      mem[at + Math.min(bytes.length, 15)] = 0;
      // Ink width: from the first glyph's left edge to the last one's right edge.
      Array.from(text).forEach(function (ch, i, all) {
        var g = font.glyphs[ch] || font.glyphs['?'];
        if (g) width += i === all.length - 1 ? g.left + (g.width || g.advance) : g.advance;
      });
      var badges = c.badges || [];
      x.lf_preview_set_slot(slot, width, font ? font.height : 0, c.icon || 0, badges[0] || 0, badges[1] || 0);
      self.texts[slot] = {text: text, font: font};
    });
  };

  Preview.prototype.icon = function (id) {
    var x = this.x, size = x.lf_preview_icon_size(id), w = size >> 8, h = size & 255, bits = new Uint8Array(w * h);
    for (var i = 0; i < w * h; i++) bits[i] = x.lf_preview_icon_pixel(id, i % w, Math.floor(i / w));
    return {width: w, height: h, pixels: bits};
  };

  // --- Drawing. Pixels hold palette argb values (0b11RRGGBB); pixel (x, y) is the unit square
  // centered on (x, y), so a shape's integer points fall on pixel centers, as on the watch.

  function Canvas(w, h) {
    this.w = w;
    this.h = h;
    this.px = new Uint8Array(w * h);
  }

  Canvas.prototype.set = function (x, y, color) {
    if (x >= 0 && y >= 0 && x < this.w && y < this.h) this.px[y * this.w + x] = color;
  };

  // Blends `color` over a pixel by `cover` (0-1), in 2-bit channels as the watch does.
  Canvas.prototype.blend = function (x, y, color, cover) {
    if (x < 0 || y < 0 || x >= this.w || y >= this.h || cover <= 0) return;
    var i = y * this.w + x;
    if (cover >= 1) {
      this.px[i] = color;
      return;
    }
    var bg = this.px[i], out = 0xC0;
    for (var shift = 0; shift <= 4; shift += 2) {
      var f = (color >> shift) & 3, b = (bg >> shift) & 3;
      out |= Math.round(f * cover + b * (1 - cover)) << shift;
    }
    this.px[i] = out;
  };

  // Coverage of each pixel in a bounding box by a shape given as an inside(x, y) test, sampled
  // 4 x 4 per pixel; anti-aliased edges blend, otherwise half covered or more is painted.
  var SUB = [-0.375, -0.125, 0.125, 0.375];
  function cover(canvas, box, inside, color, antialias) {
    var x0 = Math.max(0, Math.floor(box[0])), y0 = Math.max(0, Math.floor(box[1]));
    var x1 = Math.min(canvas.w - 1, Math.ceil(box[2])), y1 = Math.min(canvas.h - 1, Math.ceil(box[3]));
    for (var y = y0; y <= y1; y++) {
      for (var x = x0; x <= x1; x++) {
        var hits = 0;
        for (var sy = 0; sy < 4; sy++) for (var sx = 0; sx < 4; sx++) if (inside(x + SUB[sx], y + SUB[sy])) hits++;
        if (!hits) continue;
        if (antialias) canvas.blend(x, y, color, hits / 16);
        else if (hits >= 8) canvas.set(x, y, color);
      }
    }
  }

  function segmentDistance2(px, py, ax, ay, bx, by) {
    var dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    var t = len2 ? Math.max(0, Math.min(1, ((px - ax) * dx + (py - ay) * dy) / len2)) : 0;
    var cx = ax + t * dx - px, cy = ay + t * dy - py;
    return cx * cx + cy * cy;
  }

  // A line `width` px wide with round ends.
  function line(canvas, a, b, width, color, antialias) {
    var r = width / 2, r2 = r * r;
    cover(canvas, [Math.min(a[0], b[0]) - r, Math.min(a[1], b[1]) - r, Math.max(a[0], b[0]) + r, Math.max(a[1], b[1]) + r],
          function (x, y) { return segmentDistance2(x, y, a[0], a[1], b[0], b[1]) <= r2; }, color, antialias);
  }

  // A filled polygon, as gpath_draw_filled: never anti-aliased; pixels whose centers are inside.
  function polygon(canvas, pts, color) {
    var y0 = Infinity, y1 = -Infinity;
    pts.forEach(function (p) { y0 = Math.min(y0, p[1]); y1 = Math.max(y1, p[1]); });
    for (var y = Math.max(0, Math.ceil(y0)); y <= Math.min(canvas.h - 1, Math.floor(y1)); y++) {
      var xs = [];
      for (var i = 0; i < pts.length; i++) {
        var a = pts[i], b = pts[(i + 1) % pts.length];
        if ((a[1] <= y && b[1] > y) || (b[1] <= y && a[1] > y)) {
          xs.push(a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]));
        }
      }
      xs.sort(function (p, q) { return p - q; });
      for (var k = 0; k + 1 < xs.length; k += 2) {
        for (var x = Math.ceil(xs[k]); x <= Math.floor(xs[k + 1]); x++) canvas.set(x, y, color);
      }
    }
  }

  function disc(canvas, c, r, color, antialias) {
    var r2 = r * r;
    cover(canvas, [c[0] - r - 1, c[1] - r - 1, c[0] + r + 1, c[1] + r + 1],
          function (x, y) { var dx = x - c[0], dy = y - c[1]; return dx * dx + dy * dy <= r2; }, color, antialias);
  }

  // An icon's picture, each of its characters in its color.
  function icon(canvas, picture, at, colors) {
    for (var i = 0; i < picture.pixels.length; i++) {
      var color = colors[String.fromCharCode(picture.pixels[i])];
      if (color !== undefined) canvas.set(at[0] + i % picture.width, at[1] + Math.floor(i / picture.width), color);
    }
  }

  function digit(canvas, glyph, at, color) {
    var x0 = at[0] + glyph.left, y0 = at[1] + glyph.top;
    for (var y = 0; y < glyph.height; y++) {
      for (var x = 0; x < glyph.width; x++) {
        if (glyph.bits[y * glyph.width + x]) canvas.set(x0 + x, y0 + y, color);
      }
    }
  }

  // The face as pixels: {width, height, round, pixels (argb per pixel)}.
  Preview.prototype.render = function (bytes, options) {
    var list = this.displayList(bytes, options);
    var aa = !(options && options.antialias === false);
    var canvas = new Canvas(list.width, list.height), self = this;
    list.ops.forEach(function (op) {
      var p = op.points;
      switch (op.kind) {
        case OP.RECT:
          for (var y = p[0][1]; y < p[0][1] + p[1][1]; y++) {
            for (var x = p[0][0]; x < p[0][0] + p[1][0]; x++) canvas.set(x, y, op.color);
          }
          break;
        case OP.LINE: line(canvas, p[0], p[1], op.width, op.color, aa); break;
        case OP.POLYGON: polygon(canvas, p, op.color); break;
        case OP.OUTLINE:
          for (var i = 0; i < p.length; i++) line(canvas, p[i], p[(i + 1) % p.length], op.width, op.color, aa);
          break;
        case OP.CIRCLE: disc(canvas, p[0], op.value, op.color, aa); break;
        case OP.ICON: icon(canvas, self.icon(op.value), p[0], {'#': op.color, o: p[1][0], w: p[1][1]}); break;
        case OP.TEXT:
          var pen = p[0][0], run = self.texts[op.value];
          Array.from(run.text).forEach(function (ch) {
            var g = run.font.glyphs[ch] || run.font.glyphs['?'];
            if (!g) return;
            if (typeof g.bits === 'string') g.bits = decodeBits(g.bits, g.width * g.height);
            digit(canvas, g, [pen, p[0][1]], op.color);
            pen += g.advance;
          });
          break;
        case OP.DIGIT: digit(canvas, list.glyphs[op.value], p[0], op.color); break;
      }
    });
    return {width: list.width, height: list.height, round: list.round, pixels: canvas.px};
  };

  // RGBA bytes for a canvas ImageData (or a PNG writer), in the colors the watch's display shows
  // (or the plain palette with {plain: true}); outside a round screen's circle is transparent.
  function toRGBA(image, options) {
    var plain = options && options.plain;
    var out = new Uint8ClampedArray(image.width * image.height * 4);
    for (var i = 0; i < image.pixels.length; i++) {
      var c = image.pixels[i] & 63, x = i % image.width, y = (i / image.width) | 0;
      var skip = image.round ? ROUND_SKIP[y < image.height / 2 ? y : image.height - 1 - y] : 0;
      var outside = x < skip || x >= image.width - skip;
      if (plain) {
        out[i * 4] = ((c >> 4) & 3) * 85;
        out[i * 4 + 1] = ((c >> 2) & 3) * 85;
        out[i * 4 + 2] = (c & 3) * 85;
      } else {
        out[i * 4] = parseInt(DISPLAY.substr(c * 6, 2), 16);
        out[i * 4 + 1] = parseInt(DISPLAY.substr(c * 6 + 2, 2), 16);
        out[i * 4 + 2] = parseInt(DISPLAY.substr(c * 6 + 4, 2), 16);
      }
      out[i * 4 + 3] = outside ? 0 : 255;
    }
    return out;
  }

  // A palette color as CSS, as the display shows it.
  function cssColor(argb) {
    return '#' + DISPLAY.substr((argb & 63) * 6, 6);
  }

  return {load: load, toRGBA: toRGBA, cssColor: cssColor, PLATFORMS: PLATFORMS};
});
