/**
 * Solunar watchface PKJS.
 *
 * Computes moon phase / sun times / solunar periods / score locally (see
 * solunar.js), and fetches pressure + current weather from Open-Meteo.
 * Everything sent to the watch is really computed or fetched — never faked.
 *
 * If geolocation fails nothing is sent: the watch then keeps showing its last
 * cached data as stale ("--") instead of pretending.
 */

'use strict';

var Clay = require('@rebble/clay');
var sol = require('./solunar');

var DEFAULT_REFRESH_MIN = 30;
var refreshTimer = null;
var currentRefreshMin = DEFAULT_REFRESH_MIN;

function normalizeRefreshMin(v) {
  var n = parseInt(v, 10);
  if (n === 15 || n === 30 || n === 60) return n;
  return DEFAULT_REFRESH_MIN;
}

function loadSavedRefreshMin() {
  try {
    var raw = localStorage.getItem('clay-settings');
    if (raw) {
      var parsed = JSON.parse(raw);
      if (parsed && parsed.DataRefresh !== undefined) {
        return normalizeRefreshMin(parsed.DataRefresh);
      }
    }
  } catch (e) {
    // ignore storage errors
  }
  return DEFAULT_REFRESH_MIN;
}

function migrateRetiredSettings() {
  try {
    var raw = localStorage.getItem('clay-settings');
    if (!raw) return;
    var parsed = JSON.parse(raw);
    if (parsed && String(parsed.DetailTrigger) === '8') {
      // v0.1.5: retired Up+Down chord ('8') falls back to default Select short ('0')
      parsed.DetailTrigger = '0';
      localStorage.setItem('clay-settings', JSON.stringify(parsed));
    }
  } catch (e) {
    // ignore storage errors
  }
}

/* ------------------------------------------------------------------ Clay --- */

var clayConfig = [
  {
    type: 'heading',
    defaultValue: 'Solunar Cove 设置 / Settings'
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: '显示 / Display'
      },
      {
        type: 'toggle',
        messageKey: 'Invert',
        label: '反色 / Invert',
        description: '仅作用于底部状态栏与详情页文字区；像素场景保持彩色。 / Affects the bottom dock and detail page text area only; the pixel scene stays colored.',
        defaultValue: false
      },
      {
        type: 'toggle',
        messageKey: 'PressureShow',
        label: '气压显示 / Show pressure',
        description: '在详情页显示气压与近 3 小时趋势（获取失败时自动隐藏）。 / Show barometric pressure and 3h trend on the detail page (hidden automatically when fetch fails).',
        defaultValue: true
      },
      {
        type: 'select',
        messageKey: 'DetailTrigger',
        label: '详情页触发方式 / Detail page trigger',
        description: '自选打开/关闭详情页的按键或手势，未选中的输入不响应；若按键被系统或快捷启动占用，请改选手势（敲边框/敲一下/敲两下/甩腕）。 / Choose the button or gesture to toggle the detail page. Unselected inputs are ignored; pick a gesture (Bezel tap / Single tap / Double tap / Wrist flick) if buttons are owned by Pebble OS or Quick Launch.',
        defaultValue: '0',
        options: [
          { label: 'Select 短按（默认） / Select short (Default)', value: '0' },
          { label: 'Select 长按 / Select long press', value: '1' },
          { label: 'Up 短按 / Up short press', value: '2' },
          { label: 'Down 短按 / Down short press', value: '3' },
          { label: '敲边框 / Bezel tap', value: '9' },
          { label: '敲一下 / Single tap', value: '4' },
          { label: '敲两下 / Double tap', value: '5' },
          { label: '甩腕 / Wrist flick', value: '6' },
          { label: '关闭 / Off', value: '7' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: '省电与刷新 / Power & Refresh'
      },
      {
        type: 'select',
        messageKey: 'AnimRate',
        label: '动画帧率 / Animation rate',
        description: '控制海湾动画刷新频率；选「关闭」时为静态画面，仅分钟跳字刷新。 / Controls scene animation interval; Off keeps a static scene updated each minute.',
        defaultValue: '1',
        options: [
          { label: '每秒（默认） / 1s (Default)', value: '1' },
          { label: '每 5 秒 / Every 5s', value: '5' },
          { label: '每 30 秒 / Every 30s', value: '30' },
          { label: '关闭（静态） / Off (Static)', value: '0' }
        ]
      },
      {
        type: 'select',
        messageKey: 'AnimTrigger',
        label: '动画触发 / Animation trigger',
        description: '「仅抬腕时」平时静态，检测到抬腕、敲击或唤醒表盘后按帧率动 10 秒；当动画帧率为「关闭」时本项不起作用。 / Wrist Raise stays static at rest and animates for 10s on wrist raise, tap or wake. Has no effect when Animation rate is Off.',
        defaultValue: '0',
        options: [
          { label: '一直（默认） / Always (Default)', value: '0' },
          { label: '仅抬腕时（10 秒） / Wrist raise (10s)', value: '1' }
        ]
      },
      {
        type: 'select',
        messageKey: 'DataRefresh',
        label: '数据刷新间隔 / Data refresh',
        description: '天气、气压与鱼讯数据的重算与拉取周期。 / How often weather, pressure and solunar data refresh.',
        defaultValue: '30',
        options: [
          { label: '每 15 分钟 / Every 15 min', value: '15' },
          { label: '每 30 分钟（默认） / Every 30 min (Default)', value: '30' },
          { label: '每 60 分钟 / Every 60 min', value: '60' }
        ]
      }
    ]
  },
  {
    type: 'submit',
    defaultValue: '保存 / Save'
  }
];

migrateRetiredSettings();
var clay = new Clay(clayConfig);

/* ---------------------------------------------------------- Open-Meteo --- */

// Map Open-Meteo weather_code to our tiny enum: 0 clear, 1 cloudy, 2 rain, 3 snow.
function mapWeather(code) {
  if (code === 0 || code === 1) return 0;
  if (code === 2 || code === 3 || code === 45 || code === 48) return 1;
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82) ||
      code >= 95) return 2;
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return 3;
  return 1;
}

function fetchWeatherPressure(lat, lng, cb) {
  var url = 'https://api.open-meteo.com/v1/forecast?latitude=' +
    lat.toFixed(3) + '&longitude=' + lng.toFixed(3) +
    '&current=weather_code,pressure_msl' +
    '&hourly=pressure_msl&past_hours=3&forecast_hours=1&timezone=auto';
  var xhr = new XMLHttpRequest();
  xhr.timeout = 15000;
  xhr.onload = function() {
    if (xhr.status < 200 || xhr.status >= 300) { cb(null); return; }
    try {
      var data = JSON.parse(this.responseText);
      var out = {};
      if (data.current && typeof data.current.weather_code === 'number') {
        out.WeatherCode = mapWeather(data.current.weather_code);
        out.WeatherValid = 1;
      } else {
        out.WeatherCode = 0;
        out.WeatherValid = 0;
      }
      if (data.current && typeof data.current.pressure_msl === 'number') {
        out.PressHPaX10 = Math.round(data.current.pressure_msl * 10);
        // 3h trend from hourly array (last = current hour, first = 3h ago)
        var trend = 0; // 0 steady, 1 up, 2 down
        if (data.hourly && data.hourly.pressure_msl &&
            data.hourly.pressure_msl.length >= 2) {
          var arr = data.hourly.pressure_msl;
          var first = arr[0];
          var last = arr[arr.length - 1];
          if (typeof first === 'number' && typeof last === 'number') {
            var d = last - first;
            if (d > 1) trend = 1;
            else if (d < -1) trend = 2;
          }
        }
        out.PressTrend = trend;
        out.PressValid = 1;
      } else {
        out.PressHPaX10 = 0;
        out.PressTrend = 0;
        out.PressValid = 0;
      }
      cb(out);
    } catch (e) {
      cb(null);
    }
  };
  xhr.onerror = function() { cb(null); };
  xhr.ontimeout = function() { cb(null); };
  xhr.open('GET', url, true);
  xhr.send();
}

/* ------------------------------------------------------------ pipeline --- */

function sendDict(dict) {
  Pebble.sendAppMessage(dict, function() {
    console.log('Solunar data sent');
  }, function(e) {
    console.log('Solunar send failed: ' + JSON.stringify(e));
  });
}

function refresh() {
  navigator.geolocation.getCurrentPosition(function(pos) {
    var lat = pos.coords.latitude;
    var lng = pos.coords.longitude;
    var dict = sol.computeAll(new Date(), lat, lng);
    fetchWeatherPressure(lat, lng, function(wp) {
      if (wp) {
        dict.WeatherCode = wp.WeatherCode;
        dict.WeatherValid = wp.WeatherValid;
        dict.PressHPaX10 = wp.PressHPaX10;
        dict.PressTrend = wp.PressTrend;
        dict.PressValid = wp.PressValid;
      } else {
        // Fetch failed: keep weather unknown (watch treats as clear) and
        // hide pressure entirely. No fake values.
        dict.WeatherCode = 0;
        dict.WeatherValid = 0;
        dict.PressHPaX10 = 0;
        dict.PressTrend = 0;
        dict.PressValid = 0;
      }
      sendDict(dict);
    });
  }, function(err) {
    // No location: send nothing. Watch keeps last cache and shows "--" for
    // stale location-dependent data instead of inventing values.
    console.log('Solunar: geolocation failed, not sending: ' +
                JSON.stringify(err));
  }, { timeout: 15000, maximumAge: 600000 });
}

function scheduleRefresh(mins) {
  var nextMin = normalizeRefreshMin(mins);
  currentRefreshMin = nextMin;
  if (refreshTimer) {
    clearInterval(refreshTimer);
    refreshTimer = null;
  }
  refreshTimer = setInterval(refresh, nextMin * 60 * 1000);
  console.log('Solunar refresh interval set to ' + nextMin + ' min');
}

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response) return;
  try {
    var settings = clay.getSettings(e.response, false);
    if (settings && settings.DataRefresh && settings.DataRefresh.value !== undefined) {
      var nextMin = normalizeRefreshMin(settings.DataRefresh.value);
      if (nextMin !== currentRefreshMin) {
        scheduleRefresh(nextMin);
      }
    }
  } catch (err) {
    console.log('Solunar DataRefresh parse skipped: ' + err);
  }
});

Pebble.addEventListener('ready', function() {
  refresh();
  scheduleRefresh(loadSavedRefreshMin());
});
