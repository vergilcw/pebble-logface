// Saved looks (requirements T3-T5): a look is the face's appearance — numerals, hands and the
// colors of all three themes — without the theme switching, signals or other behaviour. Looks are
// kept on the phone under a name, and can be shared as a short text code.
var settings = require('./settings.js');

var APPEARANCE = ['font', 'roundSize', 'numerals', 'handShape', 'hourFill', 'minuteFill', 'handWidth',
                  'windowFrom', 'windowTo', 'halo', 'seconds'];
var MAX_LOOKS = 20;
var MAX_NAME = 32;
var CODE_PREFIX = 'LF1-';

// The appearance part of a settings object, completed with defaults.
function appearance(s) {
  var full = settings.complete(s);
  var look = {};
  APPEARANCE.forEach(function (key) { look[key] = full[key]; });
  look.colors = full.colors;
  return look;
}

// Settings with a look's appearance applied; everything else is kept.
function apply(s, look) {
  var out = settings.complete(s);
  var a = appearance(look);
  APPEARANCE.forEach(function (key) { out[key] = a[key]; });
  out.colors = a.colors;
  return out;
}

function cleanName(name) {
  return String(name || '').replace(/\s+/g, ' ').trim().slice(0, MAX_NAME);
}

// --- Share codes: 'LF1-' + base64url of [11 appearance bytes, n, then n (slot, color) pairs] where
// slot = theme * 12 + element for each color override. A look with a few overrides is about 25
// characters.
var B64 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_';

function toBase64(bytes) {
  var out = '';
  for (var i = 0; i < bytes.length; i += 3) {
    var n = (bytes[i] << 16) | ((bytes[i + 1] || 0) << 8) | (bytes[i + 2] || 0);
    out += B64[(n >> 18) & 63] + B64[(n >> 12) & 63];
    if (i + 1 < bytes.length) out += B64[(n >> 6) & 63];
    if (i + 2 < bytes.length) out += B64[n & 63];
  }
  return out;
}

function fromBase64(text) {
  var bytes = [], bits = 0, value = 0;
  for (var i = 0; i < text.length; i++) {
    var v = B64.indexOf(text[i]);
    if (v < 0) return null;
    value = (value << 6) | v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      bytes.push((value >> bits) & 255);
    }
  }
  return bytes;
}

// The appearance bytes are the same fields, in the same order and encoding, as in the watch's
// settings block (settings.encode), so the two cannot disagree.
// APPEARANCE lists them in that order, from font (byte 6) to seconds (byte 16).
var FIELD_OFFSET = 6;
var COLOR_OFFSET = settings.COLOR_OFFSET;
var COLOR_END = COLOR_OFFSET + settings.THEMES.length * settings.ELEMENTS.length;

function toCode(look) {
  var bytes = settings.encode(apply(settings.defaults(), look));
  var out = bytes.slice(FIELD_OFFSET, FIELD_OFFSET + APPEARANCE.length);
  var colors = bytes.slice(COLOR_OFFSET, COLOR_END);
  var pairs = [];
  colors.forEach(function (c, slot) { if (c) pairs.push(slot, c); });
  out.push(pairs.length / 2);
  return CODE_PREFIX + toBase64(out.concat(pairs));
}

// The look in a code, or null if it isn't one.
function fromCode(code) {
  var text = String(code || '').trim();
  if (text.indexOf(CODE_PREFIX) !== 0) return null;
  var bytes = fromBase64(text.slice(CODE_PREFIX.length));
  if (!bytes || bytes.length < APPEARANCE.length + 1) return null;
  var count = bytes[APPEARANCE.length];
  if (bytes.length !== APPEARANCE.length + 1 + 2 * count) return null;
  var f = bytes;
  var look = {
    font: f[0], roundSize: Math.min(f[1], 2), numerals: !!f[2],
    handShape: settings.SHAPES[f[3]], hourFill: settings.FILLS[f[4]], minuteFill: settings.FILLS[f[5]],
    handWidth: settings.WIDTHS[f[6]], windowFrom: f[7], windowTo: f[8], halo: !!f[9],
    seconds: settings.SECONDS[f[10]], colors: {light: {}, dark: {}, night: {}}
  };
  for (var i = 0; i < count; i++) {
    var slot = bytes[APPEARANCE.length + 1 + 2 * i], color = bytes[APPEARANCE.length + 2 + 2 * i];
    var theme = settings.THEMES[Math.floor(slot / settings.ELEMENTS.length)];
    var element = settings.ELEMENTS[slot % settings.ELEMENTS.length];
    if (!theme || color < 0xC0) return null;
    look.colors[theme][element] = color;
  }
  // Anything out of range falls back to its default, as on the watch.
  var d = settings.defaults();
  APPEARANCE.forEach(function (key) { if (look[key] === undefined) look[key] = d[key]; });
  if (!(look.windowFrom < look.windowTo && look.windowTo <= 100)) {
    look.windowFrom = d.windowFrom;
    look.windowTo = d.windowTo;
  }
  return appearance(look);
}

// --- The saved list: [{name, look}], newest first, names unique (case-insensitive).
function saveLook(list, name, look) {
  name = cleanName(name);
  if (!name) return {error: 'A look needs a name.'};
  var rest = list.filter(function (item) { return item.name.toLowerCase() !== name.toLowerCase(); });
  if (rest.length >= MAX_LOOKS) return {error: 'You can keep up to ' + MAX_LOOKS + ' looks.'};
  return {list: [{name: name, look: appearance(look)}].concat(rest)};
}

function renameLook(list, from, to) {
  to = cleanName(to);
  if (!to) return {error: 'A look needs a name.'};
  var clash = list.some(function (item) {
    return item.name.toLowerCase() === to.toLowerCase() && item.name !== from;
  });
  if (clash) return {error: 'There is already a look called ' + to + '.'};
  return {list: list.map(function (item) { return item.name === from ? {name: to, look: item.look} : item; })};
}

function deleteLook(list, name) {
  return {list: list.filter(function (item) { return item.name !== name; })};
}

module.exports = {
  APPEARANCE: APPEARANCE, MAX_LOOKS: MAX_LOOKS, appearance: appearance, apply: apply,
  toCode: toCode, fromCode: fromCode, saveLook: saveLook, renameLook: renameLook, deleteLook: deleteLook
};
