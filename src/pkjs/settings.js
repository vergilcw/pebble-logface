// Settings as the phone keeps them (a plain object, also handed to the settings page) and their
// version-1 bytes for the watch (src/c/core/settings.h has the layout; the two must agree, and
// tests/fixtures/settings_v1.json pins them together).

var THEME_MODES = ['auto', 'light', 'dark', 'night'];
var SHAPES = ['standard', 'paddle', 'sword', 'baton', 'alpha', 'dauphine', 'pencil'];
var FILLS = ['solid', 'hollow', 'lume'];
var WIDTHS = ['small', 'medium', 'large'];
var SECONDS = ['off', 'plain', 'arrow'];
var ELEMENTS = ['dial', 'numerals', 'markers', 'ticks', 'hour', 'hourInterior', 'minute',
                'minuteInterior', 'second', 'pin', 'quiet', 'contrast'];

function defaults() {
  return {
    themeMode: 'auto', sunMinutes: 5, nightFrom: '20:00', nightTo: '07:00',
    font: 0, roundSize: 0, numerals: true,
    handShape: 'paddle', hourFill: 'hollow', minuteFill: 'solid', handWidth: 'medium',
    windowFrom: 10, windowTo: 75, halo: false, seconds: 'off',
    vibeDisconnect: false, vibeHourly: false, hourlyFrom: 8, hourlyTo: 22, quietIcon: true,
    colors: {}
  };
}

// Missing fields take their defaults.
function complete(settings) {
  var out = defaults();
  for (var key in settings || {}) {
    if (Object.prototype.hasOwnProperty.call(out, key)) out[key] = settings[key];
  }
  out.colors = Object.assign({}, (settings && settings.colors) || {});
  return out;
}

function index(list, value, fallback) {
  var i = list.indexOf(value);
  return i >= 0 ? i : list.indexOf(fallback);
}

// "HH:MM" as quarter hours since midnight.
function quarters(hhmm) {
  var parts = String(hhmm).split(':');
  var minutes = (parseInt(parts[0], 10) || 0) * 60 + (parseInt(parts[1], 10) || 0);
  return Math.max(0, Math.min(95, Math.round(minutes / 15)));
}

function clamp(value, lo, hi) {
  value = Math.round(Number(value));
  return isNaN(value) ? lo : Math.max(lo, Math.min(hi, value));
}

function encode(settings) {
  var s = complete(settings);
  var d = defaults();
  var bytes = [76, 1,
    index(THEME_MODES, s.themeMode, d.themeMode), clamp(s.sunMinutes, 1, 60),
    quarters(s.nightFrom), quarters(s.nightTo), clamp(s.font, 0, 255), clamp(s.roundSize, 0, 2),
    s.numerals ? 1 : 0, index(SHAPES, s.handShape, d.handShape), index(FILLS, s.hourFill, d.hourFill),
    index(FILLS, s.minuteFill, d.minuteFill), index(WIDTHS, s.handWidth, d.handWidth),
    clamp(s.windowFrom, 0, 99), clamp(s.windowTo, 1, 100), s.halo ? 1 : 0,
    index(SECONDS, s.seconds, d.seconds), s.vibeDisconnect ? 1 : 0, s.vibeHourly ? 1 : 0,
    clamp(s.hourlyFrom, 0, 23), clamp(s.hourlyTo, 0, 23), s.quietIcon ? 1 : 0];
  ELEMENTS.forEach(function (name) {
    var c = s.colors[name];
    bytes.push(typeof c === 'number' && c >= 0xC0 && c <= 0xFF ? c : 0);
  });
  return bytes;
}

module.exports = {
  THEME_MODES: THEME_MODES, SHAPES: SHAPES, FILLS: FILLS, WIDTHS: WIDTHS, SECONDS: SECONDS,
  ELEMENTS: ELEMENTS, defaults: defaults, complete: complete, encode: encode
};
