// Sunrise and sunset from a position and a date, computed on the phone with no network
// (the NOAA solar calculator's equations: Meeus, Astronomical Algorithms). Accurate to about a
// minute between the polar circles, which is plenty for switching to the Night theme.

var RAD = Math.PI / 180;
var ZENITH = 90.833;   // the sun's upper edge on the horizon, with refraction

function julianDay(year, month, day) {
  if (month <= 2) { year -= 1; month += 12; }
  var a = Math.floor(year / 100);
  var b = 2 - a + Math.floor(a / 4);
  return Math.floor(365.25 * (year + 4716)) + Math.floor(30.6001 * (month + 1)) + day + b - 1524.5;
}

// The sun's declination (degrees) and the equation of time (minutes) at Julian century t.
function solar(t) {
  var l0 = (280.46646 + t * (36000.76983 + 0.0003032 * t)) % 360;
  var m = 357.52911 + t * (35999.05029 - 0.0001537 * t);
  var e = 0.016708634 - t * (0.000042037 + 0.0000001267 * t);
  var c = Math.sin(m * RAD) * (1.914602 - t * (0.004817 + 0.000014 * t)) +
          Math.sin(2 * m * RAD) * (0.019993 - 0.000101 * t) + Math.sin(3 * m * RAD) * 0.000289;
  var omega = 125.04 - 1934.136 * t;
  var lambda = l0 + c - 0.00569 - 0.00478 * Math.sin(omega * RAD);
  var eps0 = 23 + (26 + (21.448 - t * (46.815 + t * (0.00059 - t * 0.001813))) / 60) / 60;
  var eps = eps0 + 0.00256 * Math.cos(omega * RAD);
  var declination = Math.asin(Math.sin(eps * RAD) * Math.sin(lambda * RAD)) / RAD;
  var y = Math.pow(Math.tan(eps * RAD / 2), 2);
  var eqTime = 4 / RAD * (y * Math.sin(2 * l0 * RAD) - 2 * e * Math.sin(m * RAD) +
      4 * e * y * Math.sin(m * RAD) * Math.cos(2 * l0 * RAD) -
      0.5 * y * y * Math.sin(4 * l0 * RAD) - 1.25 * e * e * Math.sin(2 * m * RAD));
  return {declination: declination, eqTime: eqTime};
}

// Minutes after UTC midnight of sunrise (rising) or sunset, or NaN if the sun doesn't cross the
// horizon that day; `cosHa` reports which way it fails.
function event(jd, lat, lon, rising, guess) {
  var s = solar((jd + guess / 1440 - 2451545) / 36525);
  var cosHa = Math.cos(ZENITH * RAD) / (Math.cos(lat * RAD) * Math.cos(s.declination * RAD)) -
              Math.tan(lat * RAD) * Math.tan(s.declination * RAD);
  if (cosHa > 1 || cosHa < -1) return {minutes: NaN, cosHa: cosHa};
  var ha = Math.acos(cosHa) / RAD * (rising ? 1 : -1);
  return {minutes: 720 - 4 * (lon + ha) - s.eqTime, cosHa: cosHa};
}

function wrap(minutes) {
  return ((Math.round(minutes) % 1440) + 1440) % 1440;
}

// Sunrise and sunset on a calendar date, in minutes after local midnight, for a place at
// latitude `lat` and longitude `lon` (degrees, east positive) whose clocks are `utcOffset`
// minutes ahead of UTC. Returns {sunrise, sunset}, or {polar: 'day'} / {polar: 'night'} when
// the sun stays up or down all day.
function sunTimes(year, month, day, lat, lon, utcOffset) {
  var jd = julianDay(year, month, day);
  var result = {};
  [true, false].forEach(function (rising) {
    var first = event(jd, lat, lon, rising, 720 - 4 * lon);
    // A second pass at the event's own time sharpens it.
    var second = isNaN(first.minutes) ? first : event(jd, lat, lon, rising, first.minutes);
    if (isNaN(second.minutes)) {
      result.polar = second.cosHa > 1 ? 'night' : 'day';
    } else {
      result[rising ? 'sunrise' : 'sunset'] = wrap(second.minutes + utcOffset);
    }
  });
  if (result.polar) return {polar: result.polar};
  return result;
}

// The two numbers the watch expects (SUNRISE, SUNSET): a polar day never turns to night
// (0, 1440); a polar night is night all day (sunset 0 before sunrise 1440).
function forWatch(times) {
  if (times.polar === 'day') return {sunrise: 0, sunset: 1440};
  if (times.polar === 'night') return {sunrise: 1440, sunset: 0};
  return {sunrise: times.sunrise, sunset: times.sunset};
}

module.exports = {sunTimes: sunTimes, forWatch: forWatch};
