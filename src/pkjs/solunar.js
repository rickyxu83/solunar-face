/**
 * solunar.js — pure computation module for the Solunar watchface.
 *
 * Runs both in PKJS (phone) and in plain Node (tools/make-test-data.js) so
 * that test injections use the exact same algorithms as production.
 *
 * Algorithm sources:
 *  - Moon age / illumination: synodic period 29.53059 days, known new moon
 *    epoch 2000-01-06 18:14 UTC (JD 2451550.2597).
 *  - Sunrise/sunset: SunCalc (Vladimir Agafonkin, github.com/mourner/suncalc)
 *    standard NOAA-style solar position approximation, ~minute accuracy.
 *  - Moon position / rise / set / transits: SunCalc moon coordinate
 *    approximation (low precision, ~arcmin) + 10-minute sampling with linear
 *    interpolation. Rise/set accuracy is roughly +/-10 min; transits similar.
 *  - Solunar periods: Major = lunar transit (upper/lower) +/- 60 min,
 *    Minor = moonrise/moonset +/- 45 min (classic solunar theory).
 *
 *  - Activity score 0..100:
 *      phase_factor  = max(0, 1 - dmin / 7.3826)
 *                      where dmin = min(distance to new moon, distance to
 *                      full moon) in days. 1.0 at new/full, 0 near quarters.
 *      overlap_factor = (# of today's periods whose window intersects a
 *                      sunrise/sunset +/-60min window) / (# of valid periods)
 *      score = round(70 * phase_factor + 30 * overlap_factor)
 */

'use strict';

var RAD = Math.PI / 180;
var DAY_MS = 86400000;
var J1970 = 2440588;
var J2000 = 2451545;
var SYNODIC = 29.53059;                 // days
var NEW_MOON_EPOCH_MS = Date.UTC(2000, 0, 6, 18, 14); // 2000-01-06 18:14 UTC

/* ---------------------------------------------------------------- moon phase */

function moonAge(date) {
  // Age in days since the last new moon (0 .. SYNODIC).
  var d = ((date.getTime() - NEW_MOON_EPOCH_MS) / DAY_MS) % SYNODIC;
  if (d < 0) d += SYNODIC;
  return d;
}

function moonIllumFromAge(age) {
  // 0 (new) .. 1 (full)
  return (1 - Math.cos(2 * Math.PI * age / SYNODIC)) / 2;
}

function moonPhaseIndexFromAge(age) {
  // 8 buckets, ~3.6913 days each: 0 New, 1 Waxing Crescent, 2 First Quarter,
  // 3 Waxing Gibbous, 4 Full, 5 Waning Gibbous, 6 Last Quarter,
  // 7 Waning Crescent.
  return Math.round(age / (SYNODIC / 8)) % 8;
}

/* ------------------------------------------------------------ solar position */

function toJulian(date) { return date.getTime() / DAY_MS - 0.5 + J1970; }
function fromJulian(j) { return new Date((j + 0.5 - J1970) * DAY_MS); }
function toDays(date) { return toJulian(date) - J2000; }

function solarMeanAnomaly(d) { return RAD * (357.5291 + 0.98560028 * d); }

function eclipticLongitude(M) {
  var C = RAD * (1.9148 * Math.sin(M) + 0.02 * Math.sin(2 * M) + 0.0003 * Math.sin(3 * M));
  var P = RAD * 102.9372; // perihelion of Earth
  return M + C + P + Math.PI;
}

function sunCoords(d) {
  var M = solarMeanAnomaly(d);
  var L = eclipticLongitude(M);
  return {
    dec: Math.asin(Math.sin(L) * Math.sin(RAD * 23.4397)),
    ra: Math.atan2(Math.sin(L) * Math.cos(RAD * 23.4397), Math.cos(L))
  };
}

function julianCycle(d, lw) { return Math.round(d - 0.0009 - lw / (2 * Math.PI)); }

function approxTransit(Ht, lw, n) { return 0.0009 + (Ht + lw) / (2 * Math.PI) + n; }

function solarTransitJ(ds, M, L) {
  return J2000 + ds + 0.0053 * Math.sin(M) - 0.0069 * Math.sin(2 * L);
}

function hourAngle(h, phi, dec) {
  var c = (Math.sin(h) - Math.sin(phi) * Math.sin(dec)) / (Math.cos(phi) * Math.cos(dec));
  if (c < -1) c = -1; else if (c > 1) c = 1;
  return Math.acos(c);
}

/** Sunrise/sunset (h = -0.833 deg) for a local-calendar date at lat/lng.
 *  Returns { sunrise: Date|null, sunset: Date|null } in local time. */
function sunTimes(date, lat, lng) {
  var lw = RAD * -lng;
  var phi = RAD * lat;
  var d = toDays(date);
  var n = julianCycle(d, lw);
  var ds = approxTransit(0, lw, n);
  var M = solarMeanAnomaly(ds);
  var L = eclipticLongitude(M);
  var dec = sunCoords(ds).dec;
  var Jnoon = solarTransitJ(ds, M, L);
  var h0 = -0.833 * RAD;
  var cosH = (Math.sin(h0) - Math.sin(phi) * Math.sin(dec)) /
             (Math.cos(phi) * Math.cos(dec));
  if (cosH < -1 || cosH > 1) return { sunrise: null, sunset: null }; // polar day/night
  var w = hourAngle(h0, phi, dec);
  var a = approxTransit(w, lw, n);
  var Jset = solarTransitJ(a, M, L);
  var Jrise = Jnoon - (Jset - Jnoon);
  return { sunrise: fromJulian(Jrise), sunset: fromJulian(Jset) };
}

/* ------------------------------------------------------------ moon position */

function moonCoords(d) {
  var L = RAD * (218.316 + 13.176396 * d);  // mean longitude
  var M = RAD * (134.963 + 13.064993 * d);  // mean anomaly
  var F = RAD * (93.272 + 13.229350 * d);   // mean distance (argument of lat)
  var l = L + RAD * 6.289 * Math.sin(M);    // ecliptic longitude
  var b = RAD * 5.128 * Math.sin(F);        // ecliptic latitude
  var e = RAD * 23.4397;
  return {
    ra: Math.atan2(Math.sin(l) * Math.cos(e) - Math.tan(b) * Math.sin(e), Math.cos(l)),
    dec: Math.asin(Math.sin(b) * Math.cos(e) + Math.cos(b) * Math.sin(e) * Math.sin(l))
  };
}

function siderealTime(d, lw) { return RAD * (280.16 + 360.9856235 * d) - lw; }

function moonAltitude(date, lat, lng) {
  var lw = RAD * -lng;
  var phi = RAD * lat;
  var d = toDays(date);
  var c = moonCoords(d);
  var H = siderealTime(d, lw) - c.ra;
  return Math.asin(Math.sin(phi) * Math.sin(c.dec) +
                   Math.cos(phi) * Math.cos(c.dec) * Math.cos(H));
}

/** Hour angle of the moon, wrapped to (-PI, PI]. */
function moonHourAngle(date, lng) {
  var lw = RAD * -lng;
  var d = toDays(date);
  var c = moonCoords(d);
  var H = siderealTime(d, lw) - c.ra;
  while (H > Math.PI) H -= 2 * Math.PI;
  while (H <= -Math.PI) H += 2 * Math.PI;
  return H;
}

/**
 * Moonrise / moonset / upper & lower transit for a local-calendar date.
 * 10-minute sampling over the day plus linear interpolation of crossings.
 * Returns { rise, set, transitUp, transitDown } — each a Date or null.
 * Accuracy ~ +/-10 min (approximate moon position algorithm).
 */
function moonTimes(date, lat, lng) {
  var STEP_MIN = 10;
  var y0 = new Date(date.getFullYear(), date.getMonth(), date.getDate()); // local midnight
  var HC = 0.133 * RAD; // moon rise/set altitude (refraction - parallax + semidiameter)

  var rise = null, set = null, tUp = null, tDown = null;

  var prevAlt = moonAltitude(y0, lat, lng) - HC;
  var prevH = moonHourAngle(y0, lng);
  var nSteps = (24 * 60) / STEP_MIN;
  for (var i = 1; i <= nSteps; i++) {
    var t = new Date(y0.getTime() + i * STEP_MIN * 60000);
    var alt = moonAltitude(t, lat, lng) - HC;
    var H = moonHourAngle(t, lng);

    if (rise === null && prevAlt < 0 && alt >= 0) {
      var fr = -prevAlt / (alt - prevAlt);
      rise = new Date(t.getTime() - (1 - fr) * STEP_MIN * 60000);
    }
    if (set === null && prevAlt >= 0 && alt < 0) {
      var fs = prevAlt / (prevAlt - alt);
      set = new Date(t.getTime() - (1 - fs) * STEP_MIN * 60000);
    }
    // Upper transit: hour angle crosses 0 from - to +.
    if (tUp === null && prevH < 0 && H >= 0 && Math.abs(H - prevH) < 1) {
      var fu = -prevH / (H - prevH);
      tUp = new Date(t.getTime() - (1 - fu) * STEP_MIN * 60000);
    }
    // Lower transit: wrapped jump +PI -> -PI (|H| large before/after).
    if (tDown === null && prevH > 1.5 && H < -1.5) {
      var dd = (H + 2 * Math.PI) - prevH;
      var fd = (Math.PI - prevH) / dd;
      tDown = new Date(t.getTime() - (1 - fd) * STEP_MIN * 60000);
    }
    prevAlt = alt;
    prevH = H;
  }
  return { rise: rise, set: set, transitUp: tUp, transitDown: tDown };
}

/* ---------------------------------------------------- solunar periods & score */

function minOfDay(date) {
  return date === null ? -1 : date.getHours() * 60 + date.getMinutes();
}

function modDay(m) { return ((m % 1440) + 1440) % 1440; }

/**
 * Build the full payload: moon phase, sun times, moon times, periods, score.
 * Times are minute-of-day local, -1 when unavailable.
 * Periods may wrap midnight: end < start means it crosses midnight.
 */
function computeAll(date, lat, lng) {
  var age = moonAge(date);
  var illum = moonIllumFromAge(age);
  var phaseIdx = moonPhaseIndexFromAge(age);

  var sun = sunTimes(date, lat, lng);
  var moon = moonTimes(date, lat, lng);

  var tu = minOfDay(moon.transitUp);
  var td = minOfDay(moon.transitDown);
  var mr = minOfDay(moon.rise);
  var ms = minOfDay(moon.set);
  var sr = minOfDay(sun.sunrise);
  var ss = minOfDay(sun.sunset);

  // Classic solunar windows: Major = transit +/- 60 min, Minor = rise/set +/- 45 min.
  function mk(center, half) {
    return center < 0 ? [-1, -1] : [modDay(center - half), modDay(center + half)];
  }
  var major1 = mk(tu, 60);
  var major2 = mk(td, 60);
  var minor1 = mk(mr, 45);
  var minor2 = mk(ms, 45);

  // --- activity score (see header comment for the formula) ---
  var dNew = Math.min(age, SYNODIC - age);
  var dFull = Math.abs(age - SYNODIC / 2);
  var dMin = Math.min(dNew, dFull);
  var phaseFactor = Math.max(0, 1 - dMin / (SYNODIC / 4)); // 1 at new/full, 0 at quarters
  var sunWins = [];
  if (sr >= 0) sunWins.push([modDay(sr - 60), modDay(sr + 60)]);
  if (ss >= 0) sunWins.push([modDay(ss - 60), modDay(ss + 60)]);
  var periods = [major1, major2, minor1, minor2];
  var valid = 0, overlap = 0;
  for (var i = 0; i < periods.length; i++) {
    var p = periods[i];
    if (p[0] < 0) continue;
    valid++;
    for (var j = 0; j < sunWins.length; j++) {
      var w = sunWins[j];
      // unwrap to linear 0..2880 for interval-intersection test
      var ps = p[0], pe = p[1]; if (pe < ps) pe += 1440;
      var ws = w[0], we = w[1]; if (we < ws) we += 1440;
      if (ps < we && ws < pe) { overlap++; break; }
    }
  }
  var overlapFactor = valid > 0 ? overlap / valid : 0;
  var score = Math.round(70 * phaseFactor + 30 * overlapFactor);

  var dd = date.getFullYear() * 10000 + (date.getMonth() + 1) * 100 + date.getDate();

  return {
    DataDate: dd,
    MoonAgeX100: Math.round(age * 100),
    MoonIllum: Math.round(illum * 100),
    MoonPhaseIdx: phaseIdx,
    SunriseMin: sr,
    SunsetMin: ss,
    Major1Start: major1[0], Major1End: major1[1],
    Major2Start: major2[0], Major2End: major2[1],
    Minor1Start: minor1[0], Minor1End: minor1[1],
    Minor2Start: minor2[0], Minor2End: minor2[1],
    MoonriseMin: mr,
    MoonsetMin: ms,
    TransitUpMin: tu,
    TransitDownMin: td,
    Score: score
  };
}

module.exports = {
  SYNODIC: SYNODIC,
  moonAge: moonAge,
  moonIllumFromAge: moonIllumFromAge,
  moonPhaseIndexFromAge: moonPhaseIndexFromAge,
  sunTimes: sunTimes,
  moonTimes: moonTimes,
  computeAll: computeAll
};
