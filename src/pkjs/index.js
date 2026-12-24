// Phone-side code (PebbleKit JS).
// - Keeps the settings (localStorage) and answers the settings page (src/config/index.html),
//   which asks for them and saves them over Pebble.sendMessage('pkjs', ...).
// - Sends the settings to the watch as one byte array (src/c/core/settings.h).
// - Works out today's sunrise and sunset from the phone's location, so the watch switches to
//   the Night theme with the sun. Nothing leaves the phone: the times are computed locally.
// - Reads the weather from the Pebble app's weather source and passes it on.
var settings = require('./settings.js');
var looks = require('./looks.js');
var sun = require('./sun.js');
var weather = require('./weather.js');

var SETTINGS_KEY = 'logface.settings';
var PLACE_KEY = 'logface.place';
var LOOKS_KEY = 'logface.looks';
var SUN_REFRESH_MS = 3 * 60 * 60 * 1000;
var WEATHER_RESEND_MS = 30 * 60 * 1000;   // the watch drops weather it hasn't heard for 3 hours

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

// The weather at the first of the user's weather locations in the Pebble app: now, and whenever it
// changes. An error (no permission yet, no weather set up) doesn't end the subscription.
var latestWeather = null;
function sendWeather() {
  if (latestWeather) send(latestWeather);
}
function watchWeather() {
  if (!Pebble.subscribeToSource) {
    console.log('LogFace: this Pebble app has no weather source');
    return;
  }
  Pebble.subscribeToSource({
    category: 'weather', item: 'location',
    properties: ['temperature', 'condition', 'condition_code', 'precipitation'],
    onData: function (update) {
      var message = weather.forWatch(update && update.instances && update.instances[0]);
      if (!message) return;
      latestWeather = message;
      sendWeather();
    },
    onError: function (e) {
      console.log('LogFace: no weather (' + (e && e.code) + ' ' + (e && e.message) + ')');
    }
  });
  setInterval(sendWeather, WEATHER_RESEND_MS);
}

Pebble.addEventListener('ready', function () {
  console.log('LogFace ' + settings.VERSION + ' on the phone');
  // Saved settings again, in case the watch missed them or has just got a new version.
  if (localStorage.getItem(SETTINGS_KEY)) sendSettings(loadSettings(), start); else start();
});

function start() {
  updateSun();
  setInterval(updateSun, SUN_REFRESH_MS);
  watchWeather();
}

function platform() {
  try {
    var info = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
    return (info && info.platform) || 'unknown';
  } catch (e) {
    return 'unknown';
  }
}

function loadLooks() {
  try {
    var list = JSON.parse(localStorage.getItem(LOOKS_KEY));
    return Array.isArray(list) ? list : [];
  } catch (e) {
    return [];
  }
}

// A change to the saved looks: stored at once, answered with the new list or an error.
function changeLooks(result) {
  if (result.error) return {error: result.error};
  localStorage.setItem(LOOKS_KEY, JSON.stringify(result.list));
  return {looks: result.list};
}

// The settings page:
//   {type: 'get'} -> {settings, defaults, themes, platform, looks, version}
//   {type: 'save', settings} -> {ok}               (ok: the watch got them)
//   {type: 'saveLook', name, look} / {type: 'renameLook', from, to} / {type: 'deleteLook', name}
//     -> {looks}, or {error} with a message for the person
//   {type: 'lookCode', look} -> {code};  {type: 'readCode', code} -> {look}, or {error}
Pebble.addEventListener('configmessage', function (e) {
  var m = e.data || {};
  if (m.type === 'get') {
    e.respond({settings: loadSettings(), defaults: settings.defaults(), themes: settings.THEME_COLORS,
               platform: platform(), looks: loadLooks(), version: settings.VERSION});
  } else if (m.type === 'saveLook') {
    e.respond(changeLooks(looks.saveLook(loadLooks(), m.name, m.look)));
  } else if (m.type === 'renameLook') {
    e.respond(changeLooks(looks.renameLook(loadLooks(), m.from, m.to)));
  } else if (m.type === 'deleteLook') {
    e.respond(changeLooks(looks.deleteLook(loadLooks(), m.name)));
  } else if (m.type === 'lookCode') {
    e.respond({code: looks.toCode(m.look)});
  } else if (m.type === 'readCode') {
    var look = looks.fromCode(m.code);
    e.respond(look ? {look: look} : {error: 'That is not a LogFace look code.'});
  } else if (m.type === 'save') {
    var s = settings.complete(m.settings);
    localStorage.setItem(SETTINGS_KEY, JSON.stringify(s));
    sendSettings(s, function (ok) { e.respond({ok: ok}); });
  } else {
    e.respond({error: 'unknown message'});
  }
});
