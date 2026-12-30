// Settings as the phone keeps them (a plain object, also handed to the settings page) and their
// version-2 bytes for the watch (src/c/core/settings.h has the layout; the two must agree, and
// tests/fixtures/settings_v2.json pins them together).

var VERSION = '0.4.2';   // as in package.json (tests/js/test_settings.js)

var THEME_MODES = ['auto', 'light', 'dark', 'night'];
var SHAPES = ['standard', 'paddle', 'sword', 'baton', 'alpha', 'dauphine', 'pencil'];
var FILLS = ['solid', 'hollow', 'lume'];
var WIDTHS = ['small', 'medium', 'large'];
var SECONDS = ['off', 'straight', 'diamond', 'circle'];
var SOURCES = ['off', 'temperature', 'date', 'steps', 'heart', 'battery'];
var QUIET_STYLES = ['zz', 'mute'];
var EDGES = ['sharp', 'light', 'smooth'];
var BATTERY_STYLES = ['upright', 'dots', 'ticks'];
var THEMES = ['light', 'dark', 'night'];
var ELEMENTS = ['dial', 'numerals', 'markers', 'ticks', 'hour', 'hourInterior', 'minute',
                'minuteInterior', 'second', 'pin', 'quiet', 'contrast'];

// The built-in themes' colors (src/c/core/theme.c; tests/js/test_settings.js checks they agree),
// for the settings page to show what an element looks like without an override.
var THEME_COLORS = {
  light: {dial: 0xFF, numerals: 0xC0, markers: 0xC0, ticks: 0xC0, hour: 0xC0, hourInterior: 0xFE,
          minute: 0xC2, minuteInterior: 0xFE, second: 0xE0, pin: 0xC0, quiet: 0xC0, contrast: 0xFF},
  dark: {dial: 0xC0, numerals: 0xFF, markers: 0xFF, ticks: 0xEA, hour: 0xFF, hourInterior: 0xFE,
         minute: 0xD7, minuteInterior: 0xFE, second: 0xF0, pin: 0xFF, quiet: 0xEA, contrast: 0xC0},
  night: {dial: 0xFF, numerals: 0xC0, markers: 0xC0, ticks: 0xC0, hour: 0xC0, hourInterior: 0xFF,
          minute: 0xC0, minuteInterior: 0xFF, second: 0xC0, pin: 0xC0, quiet: 0xC0, contrast: 0xFF}
};

function defaults() {
  return {
    themeMode: 'auto', sunMinutes: 5, nightFrom: '20:00', nightTo: '07:00',
    font: 2, roundSize: 0, numerals: true,
    handShape: 'standard', hourFill: 'solid', minuteFill: 'solid', handWidth: 'medium',
    windowFrom: 10, windowTo: 75, halo: false, seconds: 'off',
    vibeDisconnect: false, vibeHourly: false, hourlyFrom: 8, hourlyTo: 22, quietIcon: true,
    track: true, top: 'temperature', right: 'date', bottom: 'steps', left: 'off',
    topSize: 'medium', rightSize: 'small', bottomSize: 'medium', leftSize: 'medium',
    dateStacked: true, quietStyle: 'zz', batteryStyle: 'upright', openPin: true, edges: 'light',
    darkMinutes: 10, redLight: true,
    colors: {light: {}, dark: {}, night: {}}   // per theme: element name -> palette argb
  };
}

// Missing fields take their defaults.
function complete(settings) {
  var out = defaults();
  for (var key in settings || {}) {
    if (Object.prototype.hasOwnProperty.call(out, key)) out[key] = settings[key];
  }
  var colors = (settings && settings.colors) || {};
  out.colors = {};
  THEMES.forEach(function (theme) { out.colors[theme] = Object.assign({}, colors[theme] || {}); });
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

// Each slot's text size, a bit for the medium ones and 32 for a large bottom one; 16 marks the byte.
function sizes(s) {
  return ['topSize', 'rightSize', 'bottomSize', 'leftSize'].reduce(function (byte, key, slot) {
    return byte | (s[key] === 'medium' ? 1 << slot : 0);
  }, s.bottomSize === 'large' ? 48 : 16);
}

function encode(settings) {
  var s = complete(settings);
  var d = defaults();
  var bytes = [76, 2,
    index(THEME_MODES, s.themeMode, d.themeMode), clamp(s.sunMinutes, 1, 60),
    quarters(s.nightFrom), quarters(s.nightTo), clamp(s.font, 0, 255), clamp(s.roundSize, 0, 2),
    s.numerals ? 1 : 0, index(SHAPES, s.handShape, d.handShape), index(FILLS, s.hourFill, d.hourFill),
    index(FILLS, s.minuteFill, d.minuteFill), index(WIDTHS, s.handWidth, d.handWidth),
    clamp(s.windowFrom, 0, 99), clamp(s.windowTo, 1, 100), s.halo ? 1 : 0,
    index(SECONDS, s.seconds, d.seconds), s.vibeDisconnect ? 1 : 0, s.vibeHourly ? 1 : 0,
    clamp(s.hourlyFrom, 0, 23), clamp(s.hourlyTo, 0, 23), s.quietIcon ? 1 : 0,
    s.track ? 1 : 0, index(SOURCES, s.top, d.top), index(SOURCES, s.right, d.right),
    index(SOURCES, s.bottom, d.bottom), index(SOURCES, s.left, d.left), s.dateStacked ? 1 : 0,
    sizes(s), index(QUIET_STYLES, s.quietStyle, d.quietStyle),
    index(BATTERY_STYLES, s.batteryStyle, d.batteryStyle)];
  THEMES.forEach(function (theme) {
    ELEMENTS.forEach(function (name) {
      var c = s.colors[theme][name];
      bytes.push(typeof c === 'number' && c >= 0xC0 && c <= 0xFF ? c : 0);
    });
  });
  bytes.push(s.openPin ? 1 : 0, index(EDGES, s.edges, d.edges),
             clamp(s.darkMinutes, 1, 60), s.redLight ? 1 : 0);
  return bytes;
}

// Where the colors start in the bytes.
var COLOR_OFFSET = 31;

module.exports = {
  VERSION: VERSION, COLOR_OFFSET: COLOR_OFFSET,
  THEME_MODES: THEME_MODES, SHAPES: SHAPES, FILLS: FILLS, WIDTHS: WIDTHS, SECONDS: SECONDS, SOURCES: SOURCES,
  QUIET_STYLES: QUIET_STYLES, BATTERY_STYLES: BATTERY_STYLES, EDGES: EDGES,
  THEMES: THEMES, THEME_COLORS: THEME_COLORS, ELEMENTS: ELEMENTS, defaults: defaults, complete: complete, encode: encode
};
