// Phone-side code (PebbleKit JS).
// - Keeps the settings (localStorage) and answers the settings page (src/config/index.html),
//   which asks for them and saves them over Pebble.sendMessage('pkjs', ...).
// - Sends the settings to the watch as one byte array (src/c/core/settings.h).
// - Works out today's sunrise and sunset from the phone's location, so the watch switches to
//   the Night theme with the sun. Nothing leaves the phone: the times are computed locally.
var settings = require('./settings.js');
var sun = require('./sun.js');

var SETTINGS_KEY = 'logface.settings';
var PLACE_KEY = 'logface.place';
var SUN_REFRESH_MS = 3 * 60 * 60 * 1000;

function loadSettings() {
  try {
    return settings.complete(JSON.parse(localStorage.getItem(SETTINGS_KEY)));
  } catch (e) {
    return settings.defaults();
  }
}

// AppMessage with a few retries: the watch may be busy or briefly out of reach.
function send(dict, done, tries) {
  tries = tries === undefined ? 3 : tries;
  Pebble.sendAppMessage(dict, function () {
    if (done) done(true);
  }, function (e) {
    if (tries > 1) {
      setTimeout(function () { send(dict, done, tries - 1); }, 1000);
    } else {
      console.log('LogFace: could not reach the watch: ' + JSON.stringify(e && e.error));
      if (done) done(false);
    }
  });
}

function sendSettings(s, done) {
  send({SETTINGS: settings.encode(s)}, done);
}

// Sun times for the place last seen; the place is kept to about 10 km, which moves sunrise
// by well under a minute.
function sendSunTimes(place) {
  var now = new Date();
  var times = sun.forWatch(sun.sunTimes(now.getFullYear(), now.getMonth() + 1, now.getDate(),
                                         place.lat, place.lon, -now.getTimezoneOffset()));
  console.log('LogFace: sunrise ' + times.sunrise + ', sunset ' + times.sunset + ' (minutes after midnight)');
  send({SUNRISE: times.sunrise, SUNSET: times.sunset});
}

function updateSun() {
  var saved = null;
  try { saved = JSON.parse(localStorage.getItem(PLACE_KEY)); } catch (e) { /* none yet */ }
  if (!navigator.geolocation) {
    if (saved) sendSunTimes(saved);
    return;
  }
  navigator.geolocation.getCurrentPosition(function (pos) {
    var place = {lat: Math.round(pos.coords.latitude * 10) / 10,
                 lon: Math.round(pos.coords.longitude * 10) / 10};
    localStorage.setItem(PLACE_KEY, JSON.stringify(place));
    sendSunTimes(place);
  }, function (err) {
    // No fix (or no permission): use the last place; without one the watch keeps its fixed
    // night window from the settings.
    console.log('LogFace: no location (' + (err && err.message) + ')');
    if (saved) sendSunTimes(saved);
  }, {timeout: 20000, maximumAge: SUN_REFRESH_MS, enableHighAccuracy: false});
}

Pebble.addEventListener('ready', function () {
  updateSun();
  setInterval(updateSun, SUN_REFRESH_MS);
});

function platform() {
  try {
    var info = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
    return (info && info.platform) || 'unknown';
  } catch (e) {
    return 'unknown';
  }
}

// The settings page: {type: 'get'} -> {settings, defaults, themes, platform};
// {type: 'save', settings} -> {ok}.
Pebble.addEventListener('configmessage', function (e) {
  var m = e.data || {};
  if (m.type === 'get') {
    e.respond({settings: loadSettings(), defaults: settings.defaults(), themes: settings.THEME_COLORS,
               platform: platform()});
  } else if (m.type === 'save') {
    var s = settings.complete(m.settings);
    localStorage.setItem(SETTINGS_KEY, JSON.stringify(s));
    sendSettings(s, function (ok) { e.respond({ok: ok}); });
  } else {
    e.respond({error: 'unknown message'});
  }
});
