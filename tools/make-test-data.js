#!/usr/bin/env node
/**
 * make-test-data.js — offline test-data injector for emulator screenshots.
 *
 * Computes REAL solunar data with the exact same module the watchface uses
 * (src/pkjs/solunar.js) for a fixed location/date, and prints a
 * `pebble send-app-message --int` argument list using the numeric message
 * keys (the CLI rejects named keys).
 *
 * Weather/pressure are injected manually (offline): pass --weather and
 * --pressure explicitly; the notes file records this.
 *
 * Usage:
 *   node tools/make-test-data.js --lat=31.30 --lng=120.58 \
 *        [--date=2026-12-06T10:00] [--weather=clear|cloudy|rain|snow] \
 *        [--pressure=1015.3] [--trend=0|1|2]
 */

'use strict';

var sol = require('../src/pkjs/solunar');

var args = {};
for (var i = 2; i < process.argv.length; i++) {
  var m = process.argv[i].match(/^--([a-z]+)=(.*)$/);
  if (m) args[m[1]] = m[2];
}

var lat = parseFloat(args.lat || '31.30');
var lng = parseFloat(args.lng || '120.58');
var date = args.date ? new Date(args.date) : new Date();
var weatherMap = { clear: 0, cloudy: 1, rain: 2, snow: 3 };
var wcode = weatherMap[args.weather || 'clear'];

var d = sol.computeAll(date, lat, lng);

var pressX10 = args.pressure ? Math.round(parseFloat(args.pressure) * 10) : 10153;
var trend = args.trend !== undefined ? parseInt(args.trend, 10) : 0;

// Numeric message keys in declaration order (see package.json).
var parts = [
  '10002=' + d.DataDate,
  '10003=' + d.MoonAgeX100,
  '10004=' + d.MoonIllum,
  '10005=' + d.MoonPhaseIdx,
  '10006=' + d.SunriseMin,
  '10007=' + d.SunsetMin,
  '10008=' + d.Major1Start,
  '10009=' + d.Major1End,
  '10010=' + d.Major2Start,
  '10011=' + d.Major2End,
  '10012=' + d.Minor1Start,
  '10013=' + d.Minor1End,
  '10014=' + d.Minor2Start,
  '10015=' + d.Minor2End,
  '10016=' + d.MoonriseMin,
  '10017=' + d.MoonsetMin,
  '10018=' + d.TransitUpMin,
  '10019=' + d.TransitDownMin,
  '10020=' + d.Score,
  '10021=' + pressX10,
  '10022=' + trend,
  '10023=1',
  '10024=' + wcode,
  '10025=1'
];

console.log('pebble send-app-message --emulator <EMU> --int ' + parts.join(' '));
console.log('');
function fmt(v) {
  if (v < 0) return '--';
  return ('0' + Math.floor(v / 60)).slice(-2) + ':' + ('0' + (v % 60)).slice(-2);
}
console.log('# injected for', date.toString(), 'lat', lat, 'lng', lng);
console.log('# moon age', (d.MoonAgeX100 / 100).toFixed(2) + 'd illum',
            d.MoonIllum + '% phase', d.MoonPhaseIdx, 'score', d.Score);
console.log('# sunrise', fmt(d.SunriseMin), 'sunset', fmt(d.SunsetMin));
console.log('# major1', fmt(d.Major1Start) + '-' + fmt(d.Major1End),
            ' major2', fmt(d.Major2Start) + '-' + fmt(d.Major2End));
console.log('# minor1', fmt(d.Minor1Start) + '-' + fmt(d.Minor1End),
            ' minor2', fmt(d.Minor2Start) + '-' + fmt(d.Minor2End));
console.log('# moonrise', fmt(d.MoonriseMin), 'moonset', fmt(d.MoonsetMin),
            'transitUp', fmt(d.TransitUpMin), 'transitDown', fmt(d.TransitDownMin));
console.log('# weather', args.weather || 'clear', 'pressure',
            (pressX10 / 10).toFixed(1), 'trend', trend);
