/**
 * Solunar Cove Pebble Plugin (provider script).
 *
 * Bundled directly into the .pbw as a standalone raw script (no require()).
 * Publishes source `fishing/activity` using the exact same solunar formulas
 * as src/pkjs/solunar.js and period rules as src/c/main.c.
 *
 * Data consistency:
 *  - Reads shared localStorage cache (`solunar-cache-v1`) written by PKJS.
 *  - When the cache is missing, from another date, or older than CACHE_TTL_MS,
 *    recomputes live from navigator.geolocation with identical formulas and
 *    refreshes the shared cache.
 */

'use strict';

var CACHE_KEY = 'solunar-cache-v1';
var CACHE_TTL_MS = 30 * 60 * 1000;
var REFRESH_INTERVAL_SEC = 900;

/* --------------------------------------------------- solunar.js (exact) --- */

var RAD = Math.PI / 180;
var DAY_MS = 86400000;
var J1970 = 2440588;
var J2000 = 2451545;
var SYNODIC = 29.53059;
var NEW_MOON_EPOCH_MS = Date.UTC(2000, 0, 6, 18, 14);

function moonAge(date) {
  var d = ((date.getTime() - NEW_MOON_EPOCH_MS) / DAY_MS) % SYNODIC;
  if (d < 0) d += SYNODIC;
  return d;
}

function moonIllumFromAge(age) {
  return (1 - Math.cos(2 * Math.PI * age / SYNODIC)) / 2;
}

function moonPhaseIndexFromAge(age) {
  return Math.round(age / (SYNODIC / 8)) % 8;
}

function toJulian(date) { return date.getTime() / DAY_MS - 0.5 + J1970; }
function fromJulian(j) { return new Date((j + 0.5 - J1970) * DAY_MS); }
function toDays(date) { return toJulian(date) - J2000; }

function solarMeanAnomaly(d) { return RAD * (357.5291 + 0.98560028 * d); }

function eclipticLongitude(M) {
  var C = RAD * (1.9148 * Math.sin(M) + 0.02 * Math.sin(2 * M) + 0.0003 * Math.sin(3 * M));
  var P = RAD * 102.9372;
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
  if (cosH < -1 || cosH > 1) return { sunrise: null, sunset: null };
  var w = hourAngle(h0, phi, dec);
  var a = approxTransit(w, lw, n);
  var Jset = solarTransitJ(a, M, L);
  var Jrise = Jnoon - (Jset - Jnoon);
  return { sunrise: fromJulian(Jrise), sunset: fromJulian(Jset) };
}

function moonCoords(d) {
  var L = RAD * (218.316 + 13.176396 * d);
  var M = RAD * (134.963 + 13.064993 * d);
  var F = RAD * (93.272 + 13.229350 * d);
  var l = L + RAD * 6.289 * Math.sin(M);
  var b = RAD * 5.128 * Math.sin(F);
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

function moonHourAngle(date, lng) {
  var lw = RAD * -lng;
  var d = toDays(date);
  var c = moonCoords(d);
  var H = siderealTime(d, lw) - c.ra;
  while (H > Math.PI) H -= 2 * Math.PI;
  while (H <= -Math.PI) H += 2 * Math.PI;
  return H;
}

function moonTimes(date, lat, lng) {
  var STEP_MIN = 10;
  var y0 = new Date(date.getFullYear(), date.getMonth(), date.getDate());
  var HC = 0.133 * RAD;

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
    if (tUp === null && prevH < 0 && H >= 0 && Math.abs(H - prevH) < 1) {
      var fu = -prevH / (H - prevH);
      tUp = new Date(t.getTime() - (1 - fu) * STEP_MIN * 60000);
    }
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

function minOfDay(date) {
  return date === null ? -1 : date.getHours() * 60 + date.getMinutes();
}

function modDay(m) { return ((m % 1440) + 1440) % 1440; }

function localDateInt(date) {
  return date.getFullYear() * 10000 + (date.getMonth() + 1) * 100 + date.getDate();
}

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

  function mk(center, half) {
    return center < 0 ? [-1, -1] : [modDay(center - half), modDay(center + half)];
  }
  var major1 = mk(tu, 60);
  var major2 = mk(td, 60);
  var minor1 = mk(mr, 45);
  var minor2 = mk(ms, 45);

  var dNew = Math.min(age, SYNODIC - age);
  var dFull = Math.abs(age - SYNODIC / 2);
  var dMin = Math.min(dNew, dFull);
  var phaseFactor = Math.max(0, 1 - dMin / (SYNODIC / 4));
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
      var ps = p[0], pe = p[1]; if (pe < ps) pe += 1440;
      var ws = w[0], we = w[1]; if (we < ws) we += 1440;
      if (ps < we && ws < pe) { overlap++; break; }
    }
  }
  var overlapFactor = valid > 0 ? overlap / valid : 0;
  var score = Math.round(70 * phaseFactor + 30 * overlapFactor);

  return {
    DataDate: localDateInt(date),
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

/* ------------------------------------------- period rules (main.c parity) */

function inPeriod(nowMin, s, e) {
  if (s < 0 || e < 0) return false;
  if (e >= s) return nowMin >= s && nowMin < e;
  return nowMin >= s || nowMin < e;
}

function minutesLeft(nowMin, s, e) {
  var left = e - nowMin;
  if (e < s) left = (nowMin >= s) ? (e + 1440 - nowMin) : (e - nowMin);
  if (left < 0) left += 1440;
  return left;
}

function evaluateStatus(dict, nowMin) {
  var majors = [
    [dict.Major1Start, dict.Major1End],
    [dict.Major2Start, dict.Major2End]
  ];
  for (var i = 0; i < majors.length; i++) {
    if (inPeriod(nowMin, majors[i][0], majors[i][1])) {
      var leftM = minutesLeft(nowMin, majors[i][0], majors[i][1]);
      return {
        shortText: 'Major',
        longText: 'Major (' + leftM + 'm left)'
      };
    }
  }
  var minors = [
    [dict.Minor1Start, dict.Minor1End],
    [dict.Minor2Start, dict.Minor2End]
  ];
  for (var j = 0; j < minors.length; j++) {
    if (inPeriod(nowMin, minors[j][0], minors[j][1])) {
      var leftN = minutesLeft(nowMin, minors[j][0], minors[j][1]);
      return {
        shortText: 'Minor',
        longText: 'Minor (' + leftN + 'm left)'
      };
    }
  }
  return {
    shortText: 'Calm',
    longText: 'Calm'
  };
}

function formatMinute(m) {
  var mm = modDay(m);
  var hh = Math.floor(mm / 60);
  var mi = mm % 60;
  return (hh < 10 ? '0' : '') + hh + ':' + (mi < 10 ? '0' : '') + mi;
}

function minuteToEpochSec(baseDate, minuteOfDay) {
  var mm = modDay(minuteOfDay);
  var dt = new Date(
    baseDate.getFullYear(),
    baseDate.getMonth(),
    baseDate.getDate(),
    Math.floor(mm / 60),
    mm % 60,
    0,
    0
  );
  return Math.floor(dt.getTime() / 1000);
}

function earliestAfter(starts, minExclusive) {
  var best = -1;
  for (var i = 0; i < starts.length; i++) {
    var s = starts[i];
    if (typeof s !== 'number' || s < 0) continue;
    if (s > minExclusive && (best < 0 || s < best)) {
      best = s;
    }
  }
  return best;
}

function findNextWindow(now, nowMin, todayStarts, getTomorrowDict, pickTomorrowStarts) {
  var todayMin = earliestAfter(todayStarts, nowMin);
  if (todayMin >= 0) {
    return {
      timestampSec: minuteToEpochSec(now, todayMin),
      shortText: formatMinute(todayMin)
    };
  }
  var tom = getTomorrowDict();
  if (!tom) return null;
  var tomMin = earliestAfter(pickTomorrowStarts(tom.dict), -1);
  if (tomMin < 0) return null;
  return {
    timestampSec: minuteToEpochSec(tom.date, tomMin),
    shortText: formatMinute(tomMin)
  };
}

/* ----------------------------------------------------- shared cache / geo */

function readCache() {
  try {
    if (typeof localStorage === 'undefined') return null;
    var raw = localStorage.getItem(CACHE_KEY);
    if (!raw) return null;
    var parsed = JSON.parse(raw);
    if (!parsed || typeof parsed !== 'object') return null;
    if (typeof parsed.dataDate !== 'number' || typeof parsed.computedAt !== 'number') return null;
    if (typeof parsed.lat !== 'number' || typeof parsed.lng !== 'number') return null;
    if (!parsed.dict || typeof parsed.dict.Score !== 'number') return null;
    return parsed;
  } catch (e) {
    return null;
  }
}

function writeCache(lat, lng, nowMs, dict) {
  try {
    if (typeof localStorage === 'undefined') return;
    localStorage.setItem(CACHE_KEY, JSON.stringify({
      version: 1,
      dataDate: dict.DataDate,
      lat: lat,
      lng: lng,
      computedAt: nowMs,
      dict: dict
    }));
  } catch (e) {
    // ignore storage errors
  }
}

function getCurrentCoords() {
  return new Promise(function(resolve, reject) {
    if (typeof navigator === 'undefined' || !navigator.geolocation ||
        typeof navigator.geolocation.getCurrentPosition !== 'function') {
      reject({ code: 2, message: 'Geolocation unavailable' });
      return;
    }
    navigator.geolocation.getCurrentPosition(
      function(pos) {
        if (!pos || !pos.coords ||
            typeof pos.coords.latitude !== 'number' ||
            typeof pos.coords.longitude !== 'number') {
          reject({ code: 2, message: 'Invalid geolocation coordinates' });
          return;
        }
        resolve({ lat: pos.coords.latitude, lng: pos.coords.longitude });
      },
      function(err) {
        reject(err || { code: 2, message: 'Geolocation failed' });
      },
      { timeout: 15000, maximumAge: 600000 }
    );
  });
}

function resolveSolunarData(now) {
  var todayDate = localDateInt(now);
  var nowMs = now.getTime();
  var cached = readCache();

  if (cached && cached.dataDate === todayDate &&
      (nowMs - cached.computedAt) >= 0 &&
      (nowMs - cached.computedAt) < CACHE_TTL_MS) {
    return Promise.resolve({
      source: 'cache',
      lat: cached.lat,
      lng: cached.lng,
      dict: cached.dict
    });
  }

  return getCurrentCoords().then(function(coords) {
    var dict = computeAll(now, coords.lat, coords.lng);
    writeCache(coords.lat, coords.lng, nowMs, dict);
    return {
      source: 'computed',
      lat: coords.lat,
      lng: coords.lng,
      dict: dict
    };
  }, function(err) {
    // If geolocation transiently fails (timeout/unavailable) and we still have
    // a same-day cache, recompute for `now` at cached coords so data stays live.
    if (cached && cached.dataDate === todayDate && (!err || err.code !== 1)) {
      var refreshed = computeAll(now, cached.lat, cached.lng);
      return {
        source: 'cache_stale_recomputed',
        lat: cached.lat,
        lng: cached.lng,
        dict: refreshed
      };
    }
    throw err;
  });
}

/* --------------------------------------------------------- plugin handler */

function buildProperties(now, lat, lng, dict) {
  var nowMin = now.getHours() * 60 + now.getMinutes();
  var status = evaluateStatus(dict, nowMin);

  var tomorrowCache = null;
  function getTomorrowDict() {
    if (tomorrowCache === null) {
      var tomDate = new Date(now.getFullYear(), now.getMonth(), now.getDate() + 1, 12, 0, 0, 0);
      tomorrowCache = {
        date: tomDate,
        dict: computeAll(tomDate, lat, lng)
      };
    }
    return tomorrowCache;
  }

  var nextMajor = findNextWindow(
    now,
    nowMin,
    [dict.Major1Start, dict.Major2Start],
    getTomorrowDict,
    function(d) { return [d.Major1Start, d.Major2Start]; }
  );

  var nextMinor = findNextWindow(
    now,
    nowMin,
    [dict.Minor1Start, dict.Minor2Start],
    getTomorrowDict,
    function(d) { return [d.Minor1Start, d.Minor2Start]; }
  );

  var props = {
    name: {
      shortText: { text: 'Solunar' },
      longText: { text: 'Solunar Cove' }
    },
    score: {
      numericValue: { value: dict.Score, min: 0, max: 100 },
      shortText: { text: String(dict.Score) }
    },
    status: {
      shortText: { text: status.shortText },
      longText: { text: status.longText }
    },
    moon_illumination: {
      numericValue: { value: dict.MoonIllum, unit: '%', min: 0, max: 100 },
      shortText: { text: dict.MoonIllum + '%' }
    }
  };

  if (nextMajor) {
    props.next_major = {
      timestamp: { value: nextMajor.timestampSec },
      shortText: { text: nextMajor.shortText }
    };
  }

  if (nextMinor) {
    props.next_minor = {
      timestamp: { value: nextMinor.timestampSec },
      shortText: { text: nextMinor.shortText }
    };
  }

  return props;
}

if (typeof Pebble !== 'undefined' && typeof Pebble.registerSourceHandler === 'function') {
  Pebble.registerSourceHandler(function(request, respond) {
    try {
      if (!request || request.category !== 'fishing' || request.item !== 'activity') {
        respond.error('PLUGIN_UNAVAILABLE', 'Unsupported source');
        return;
      }

      var now = new Date();
      return resolveSolunarData(now).then(function(res) {
        var props = buildProperties(now, res.lat, res.lng, res.dict);
        console.log('Solunar plugin fishing/activity ok: src=' + res.source +
                    ' score=' + res.dict.Score +
                    ' status=' + props.status.shortText.text +
                    (props.next_major ? ' nextMaj=' + props.next_major.shortText.text : '') +
                    (props.next_minor ? ' nextMin=' + props.next_minor.shortText.text : ''));
        respond.data({
          validUntilMs: now.getTime() + REFRESH_INTERVAL_SEC * 1000,
          instances: [
            {
              instanceId: 'current',
              properties: props
            }
          ]
        });
      }, function(err) {
        var isDenied = err && (err.code === 1 || err.code === 'PERMISSION_DENIED');
        var code = isDenied ? 'PERMISSION_DENIED' : 'PLUGIN_UNAVAILABLE';
        var msg = (err && err.message) ? String(err.message) : 'Location unavailable';
        console.log('Solunar plugin fishing/activity error (' + code + '): ' + msg);
        respond.error(code, msg);
      });
    } catch (e) {
      console.log('Solunar plugin unexpected error: ' + e);
      respond.error('UNKNOWN', String(e));
    }
  });
}
