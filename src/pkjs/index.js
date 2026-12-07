/**
 * Solunar watchface PKJS.
 *
 * Computes moon phase / sun times / solunar periods / score locally (see
 * solunar.js). Weather condition prefers Pebble's official Plugins API
 * (`weather/location`) when available and enabled, falling back automatically
 * to Open-Meteo when plugins are unavailable or disabled. Barometric pressure
 * and 3-hour trend are fetched from Open-Meteo (not provided by weather/location).
 * Everything sent to the watch is really computed or fetched — never faked.
 *
 * If geolocation fails nothing is sent for solunar/pressure: the watch keeps
 * showing its last cached data as stale ("--") instead of pretending.
 */

'use strict';

// v0.1.36 RELEASE: diagnostic upload AND the local diagnostics page permanently removed
// (no endpoint/token/diag UI in the package; telemetry = watch-side APP_LOG only).

var Clay = require('@rebble/clay');
var sol = require('./solunar');
var i18nData = require('./i18n');
var I18N = i18nData.I18N;
var LANG_OPTIONS = i18nData.LANG_OPTIONS;

var DEFAULT_REFRESH_MIN = 30;
var DEFAULT_WEATHER_SOURCE = 'auto'; // 'auto' (plugin first) | 'openmeteo'
var PLUGIN_MAX_AGE_MS = 90 * 60 * 1000;

var refreshTimer = null;
var currentRefreshMin = DEFAULT_REFRESH_MIN;
var currentWeatherSource = DEFAULT_WEATHER_SOURCE;
var weatherPluginSub = null;
var pluginWeather = {
  valid: 0,
  code: 0,
  updatedAt: 0,
  validUntilMs: 0,
  pluginUuid: '',
  condCode: '',
  condText: '',
  tempText: '',
  windText: ''
};

function normalizeRefreshMin(v) {
  var n = parseInt(v, 10);
  if (n === 15 || n === 30 || n === 60) return n;
  return DEFAULT_REFRESH_MIN;
}

function normalizeWeatherSource(v) {
  return (v === 'openmeteo') ? 'openmeteo' : DEFAULT_WEATHER_SOURCE;
}

function normalizeAnimMode(v) {
  return (v === '0' || v === 0 || v === false) ? '0' : '1';
}

function migrateLegacyClaySettings() {
  try {
    var raw = localStorage.getItem('clay-settings');
    if (!raw) return;
    var parsed = JSON.parse(raw);
    if (!parsed || typeof parsed !== 'object') return;
    var changed = false;
    if (parsed.AnimMode === undefined && parsed.AnimRate !== undefined) {
      parsed.AnimMode = (parsed.AnimRate === '0' || parsed.AnimRate === 0) ? '0' : '1';
      delete parsed.AnimRate;
      delete parsed.AnimTrigger;
      changed = true;
    }
    // v0.1.36: migrate 3-tier RaiseSensitivity (0 Conservative / 1 Normal / 2 Aggressive)
    // to 2-option scene RaiseMode (0 Standing & Sitting / 1 With Lying).
    if (parsed.RaiseMode === undefined && parsed.RaiseSensitivity !== undefined) {
      var oldS = String(parsed.RaiseSensitivity);
      parsed.RaiseMode = (oldS === '0') ? '0' : '1';
      delete parsed.RaiseSensitivity;
      changed = true;
    }
    // v0.1.36: migrate v0.1.35 LowerOff toggle to 5-option LowerOffDelay select (0 Off / 1 Now).
    if (parsed.LowerOffDelay === undefined && parsed.LowerOff !== undefined) {
      var off = (parsed.LowerOff === false || parsed.LowerOff === 'false' ||
                 parsed.LowerOff === 0 || parsed.LowerOff === '0');
      parsed.LowerOffDelay = off ? '0' : '1';
      delete parsed.LowerOff;
      changed = true;
    }
    if (changed) {
      localStorage.setItem('clay-settings', JSON.stringify(parsed));
    }
  } catch (e) {
    // ignore storage errors
  }
}

function loadSavedSettings() {
  migrateLegacyClaySettings();
  var out = {
    refreshMin: DEFAULT_REFRESH_MIN,
    weatherSource: DEFAULT_WEATHER_SOURCE
  };
  try {
    var raw = localStorage.getItem('clay-settings');
    if (raw) {
      var parsed = JSON.parse(raw);
      if (parsed) {
        if (parsed.DataRefresh !== undefined) {
          out.refreshMin = normalizeRefreshMin(parsed.DataRefresh);
        }
        if (parsed.WeatherSource !== undefined) {
          out.weatherSource = normalizeWeatherSource(parsed.WeatherSource);
        }
      }
    }
  } catch (e) {
    // ignore storage errors
  }
  return out;
}

/* ------------------------------------------------------------------ Clay --- */

var clayConfig = [
  {
    type: 'heading',
    id: 'Heading',
    size: 1,
    defaultValue: 'Solunar Cove 设置'
  },
  {
    type: 'section',
    items: [
      {
        type: 'select',
        messageKey: 'Lang',
        defaultValue: 'zh',
        label: '语言 / Language',
        description: '同时设置本菜单与手表详情页、状态栏的显示语言',
        options: LANG_OPTIONS
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        id: 'SecDisplay',
        defaultValue: '显示'
      },
      {
        type: 'toggle',
        messageKey: 'Invert',
        label: '反色',
        description: '仅作用于底部状态栏与详情页文字区；像素场景保持彩色',
        defaultValue: false
      },
      {
        type: 'toggle',
        messageKey: 'PressureShow',
        label: '气压显示',
        description: '在详情页显示气压与近 3 小时趋势（获取失败时自动隐藏）',
        defaultValue: true
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        id: 'SecAnim',
        defaultValue: '动画'
      },
      {
        type: 'select',
        messageKey: 'AnimMode',
        label: '动画',
        description: '「仅看表时」在抬腕看表或交互时播放动画，放下手腕后自动静止省电；数据刷新不受影响',
        defaultValue: '1',
        options: [
          { label: '仅看表时（默认）', value: '1' },
          { label: '关闭', value: '0' }
        ]
      },
      {
        type: 'select',
        messageKey: 'AnimDuration',
        label: '动画时长',
        description: '每次看表或交互后动画播放的最长时长；到时自动静止省电，重新抬腕即再次播放',
        defaultValue: '8',
        options: [
          { label: '5 秒', value: '5' },
          { label: '8 秒（默认）', value: '8' },
          { label: '15 秒', value: '15' },
          { label: '直到放下手腕', value: '0' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        id: 'SecRaiseLight',
        defaultValue: '抬腕亮屏'
      },
      {
        type: 'toggle',
        messageKey: 'SmartRaiseLight',
        label: '智能抬腕亮屏',
        defaultValue: true
      },
      {
        type: 'select',
        messageKey: 'RaiseMode',
        label: '抬腕模式',
        defaultValue: '1',
        options: [
          { label: '站坐', value: '0' },
          { label: '站坐+躺姿', value: '1' }
        ]
      },
      {
        type: 'select',
        messageKey: 'ViewAngle',
        label: '观看角度',
        defaultValue: '0',
        options: [
          { label: '标准', value: '0' },
          { label: '偏低', value: '1' },
          { label: '平放', value: '2' }
        ]
      },
      {
        type: 'select',
        messageKey: 'LowerOffDelay',
        label: '放下熄灯',
        defaultValue: '1',
        options: [
          { label: '关闭', value: '0' },
          { label: '立即', value: '1' },
          { label: '3 秒', value: '2' },
          { label: '5 秒', value: '3' },
          { label: '8 秒', value: '4' }
        ]
      },
      {
        type: 'toggle',
        messageKey: 'QuietTime',
        label: '勿扰时段不亮',
        defaultValue: false
      },
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        id: 'SecData',
        defaultValue: '数据'
      },
      {
        type: 'select',
        messageKey: 'WeatherSource',
        label: '天气来源',
        description: '「自动」优先读取 Pebble 天气插件，不可用时自动回退 Open-Meteo；气压与 3 小时趋势由 Open-Meteo 补齐',
        defaultValue: 'auto',
        options: [
          { label: '自动（优先 Pebble 插件）', value: 'auto' },
          { label: '仅 Open-Meteo', value: 'openmeteo' }
        ]
      },
      {
        type: 'select',
        messageKey: 'DataRefresh',
        label: '数据刷新间隔',
        description: '天气、气压与鱼讯数据的重算与拉取周期',
        defaultValue: '30',
        options: [
          { label: '每 15 分钟', value: '15' },
          { label: '每 30 分钟（默认）', value: '30' },
          { label: '每 60 分钟', value: '60' }
        ]
      }
    ]
  },
  {
    type: 'submit',
    id: 'Submit',
    defaultValue: '保存'
  }
];

function customClayFn() {
  var clayConfig = this;
  var currentLang = 'zh';

  function pick(val, fb) {
    return (typeof val === 'string' && val.length > 0) ? val : fb;
  }

  function applyLang(lang) {
    currentLang = lang || 'zh';
    var all = clayConfig.meta && clayConfig.meta.userData && clayConfig.meta.userData.i18n;
    if (!all) { return; }
    var en = all.en || {};
    var dict = all[currentLang] || en;

    var heading = clayConfig.getItemById('Heading');
    var headingText = pick(dict.heading, en.heading);
    if (heading && headingText) { heading.set(headingText); }
    var submit = clayConfig.getItemById('Submit');
    var submitText = pick(dict.submit, en.submit);
    if (submit && submitText) { submit.set(submitText); }

    var enSecs = en.sections || {};
    var dSecs = dict.sections || {};
    var secIds = Object.keys(enSecs);
    for (var s = 0; s < secIds.length; s++) {
      var sid = secIds[s];
      var secHeading = clayConfig.getItemById(sid);
      var secText = pick(dSecs[sid], enSecs[sid]);
      if (secHeading && secText) { secHeading.set(secText); }
    }

    var keys = Object.keys(en);
    for (var k = 0; k < keys.length; k++) {
      var key = keys[k];
      if (key === 'heading' || key === 'submit' || key === 'sections' ||
          key.indexOf('raiseSensInfo') === 0) { continue; }
      var item = clayConfig.getItemByMessageKey(key);
      if (!item || !item.$element || !item.$element[0]) { continue; }
      var el = item.$element[0];
      var enEntry = en[key] || {};
      var entry = dict[key] || {};
      var type = item.config && item.config.type;
      var labelText = pick(entry.label, enEntry.label);
      var descText = pick(entry.description, enEntry.description);

      if (type === 'select') {
        var sLabel = el.querySelector('.label');
        if (sLabel && labelText) { sLabel.textContent = labelText; }
        if (enEntry.options) {
          var opts = el.querySelectorAll('option');
          for (var j = 0; j < opts.length && j < enEntry.options.length; j++) {
            opts[j].textContent = pick(entry.options && entry.options[j], enEntry.options[j]);
          }
          var sel = el.querySelector('select');
          var valSpan = el.querySelector('.value');
          if (sel && valSpan && opts[sel.selectedIndex]) {
            valSpan.textContent = opts[sel.selectedIndex].textContent;
          }
        }
      } else if (type === 'toggle') {
        var tLabel = el.querySelector('.label');
        if (tLabel && labelText) { tLabel.textContent = labelText; }
      }
      if (descText) {
        var desc = el.querySelector('.description');
        if (desc) { desc.textContent = descText; }
      }
    }
  }

  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function() {
    var langItem = clayConfig.getItemByMessageKey('Lang');
    if (!langItem) { return; }
    applyLang(langItem.get() || 'zh');
    langItem.on('change', function() {
      applyLang(langItem.get() || 'zh');
    });
  });
}

migrateLegacyClaySettings();
var clay = new Clay(clayConfig, customClayFn, {
  autoHandleEvents: false,
  userData: { i18n: I18N }
});

/* ---------------------------------------------------- Weather Mapping --- */

// Watch weather enum:
//   0 clear, 1 cloudy (partly cloudy), 2 rain, 3 snow,
//   4 fog, 5 storm (thunderstorm), 6 overcast
var WX_CLEAR    = 0;
var WX_CLOUDY   = 1;
var WX_RAIN     = 2;
var WX_SNOW     = 3;
var WX_FOG      = 4;
var WX_STORM    = 5;
var WX_OVERCAST = 6;

// Map Open-Meteo WMO weather_code to our watch enum.
function mapWeather(code) {
  if (code === 0 || code === 1) return WX_CLEAR;
  if (code === 2) return WX_CLOUDY;
  if (code === 3) return WX_OVERCAST;
  if (code === 45 || code === 48) return WX_FOG;
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return WX_RAIN;
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return WX_SNOW;
  if (code >= 95) return WX_STORM;
  return WX_CLOUDY;
}

function propText(prop) {
  if (!prop) return '';
  if (prop.longText && typeof prop.longText.text === 'string' && prop.longText.text) {
    return prop.longText.text;
  }
  if (prop.shortText && typeof prop.shortText.text === 'string' && prop.shortText.text) {
    return prop.shortText.text;
  }
  return '';
}

function propShort(prop) {
  if (!prop) return '';
  if (prop.shortText && typeof prop.shortText.text === 'string' && prop.shortText.text) {
    return prop.shortText.text;
  }
  if (prop.longText && typeof prop.longText.text === 'string' && prop.longText.text) {
    return prop.longText.text;
  }
  if (prop.numericValue && prop.numericValue.value !== undefined) {
    return String(prop.numericValue.value) + (prop.numericValue.unit || '');
  }
  return '';
}

// Map Pebble weather/location plugin condition_code + condition text onto our watch enum.
// Checks descriptive `condition` text first for fog/thunder since Pebble's 9-value
// `condition_code` collapses fog into `cloudy` and thunder into `heavy_rain`/`light_rain`.
function mapPluginWeather(condCode, condText) {
  var code = String(condCode || '').toLowerCase().trim();
  var text = String(condText || '').toLowerCase().trim();

  if (/thunder|storm|lightning|squall|tornado/.test(text)) {
    return { code: WX_STORM, valid: 1 };
  }
  if (/fog|mist|haze|smoke|dust/.test(text)) {
    return { code: WX_FOG, valid: 1 };
  }

  if (code === 'sun' || code === 'clear') return { code: WX_CLEAR, valid: 1 };
  if (code === 'partly_cloudy') return { code: WX_CLOUDY, valid: 1 };
  if (code === 'cloudy') return { code: WX_OVERCAST, valid: 1 };
  if (code === 'light_rain' || code === 'heavy_rain') return { code: WX_RAIN, valid: 1 };
  if (code === 'light_snow' || code === 'heavy_snow' || code === 'rain_and_snow') {
    return { code: WX_SNOW, valid: 1 };
  }
  if (code === 'fog') return { code: WX_FOG, valid: 1 };
  if (code === 'thunderstorm' || code === 'storm') return { code: WX_STORM, valid: 1 };

  // Fallback text matching when condition_code is absent or 'unknown'
  if (/snow|sleet|blizzard|flurr|freezing/.test(text)) return { code: WX_SNOW, valid: 1 };
  if (/rain|drizzle|shower/.test(text)) return { code: WX_RAIN, valid: 1 };
  if (/overcast/.test(text)) return { code: WX_OVERCAST, valid: 1 };
  if (/partly|mostly|cloud/.test(text)) return { code: WX_CLOUDY, valid: 1 };
  if (/clear|sun|fair/.test(text)) return { code: WX_CLEAR, valid: 1 };

  return { code: WX_CLEAR, valid: 0 };
}

function isPluginWeatherFresh() {
  if (currentWeatherSource !== 'auto') return false;
  if (!pluginWeather.valid) return false;
  var now = Date.now();
  if (pluginWeather.validUntilMs && now < pluginWeather.validUntilMs + 10 * 60 * 1000) {
    return true;
  }
  return (now - pluginWeather.updatedAt) < PLUGIN_MAX_AGE_MS;
}

function clearPluginWeather() {
  pluginWeather.valid = 0;
  pluginWeather.code = 0;
  pluginWeather.updatedAt = 0;
  pluginWeather.validUntilMs = 0;
  pluginWeather.pluginUuid = '';
  pluginWeather.condCode = '';
  pluginWeather.condText = '';
  pluginWeather.tempText = '';
  pluginWeather.windText = '';
}

function unsubscribeWeatherPlugin() {
  if (weatherPluginSub && typeof weatherPluginSub.unsubscribe === 'function') {
    try {
      weatherPluginSub.unsubscribe();
    } catch (e) {
      // ignore unsubscribe errors
    }
  }
  weatherPluginSub = null;
}

function subscribeWeatherPlugin() {
  unsubscribeWeatherPlugin();
  if (currentWeatherSource !== 'auto') {
    clearPluginWeather();
    console.log('Solunar weather plugin skipped (source=openmeteo)');
    return;
  }
  if (typeof Pebble === 'undefined' || typeof Pebble.subscribeToSource !== 'function') {
    clearPluginWeather();
    console.log('Solunar weather plugin unavailable (legacy app/env), using Open-Meteo fallback');
    return;
  }
  try {
    weatherPluginSub = Pebble.subscribeToSource({
      category: 'weather',
      item: 'location',
      properties: ['name', 'condition_code', 'condition', 'temperature', 'wind_speed'],
      onData: function(envelope) {
        var instances = envelope && envelope.instances;
        var loc = (instances && instances.length > 0) ? instances[0] : null;
        var p = loc && loc.properties;
        if (!p) {
          console.log('Solunar plugin weather: empty instance, keeping fallback');
          return;
        }
        var condCode = propShort(p.condition_code);
        var condText = propText(p.condition);
        var mapped = mapPluginWeather(condCode, condText);
        if (!mapped.valid) {
          console.log('Solunar plugin weather unknown (' + condCode + '/' + condText + '), keeping fallback');
          return;
        }
        pluginWeather.valid = 1;
        pluginWeather.code = mapped.code;
        pluginWeather.updatedAt = Date.now();
        pluginWeather.validUntilMs = (envelope && envelope.validUntilMs) || 0;
        pluginWeather.pluginUuid = (envelope && envelope.pluginUuid) || '';
        pluginWeather.condCode = condCode;
        pluginWeather.condText = condText;
        pluginWeather.tempText = propShort(p.temperature);
        pluginWeather.windText = propShort(p.wind_speed);
        console.log('Solunar plugin weather ok: code=' + mapped.code +
                    ' (' + condCode + '/' + condText +
                    (pluginWeather.tempText ? ', ' + pluginWeather.tempText : '') +
                    (pluginWeather.windText ? ', ' + pluginWeather.windText : '') + ')');
        if (currentWeatherSource === 'auto') {
          sendDict({
            WeatherCode: pluginWeather.code,
            WeatherValid: 1
          });
        }
      },
      onError: function(err) {
        var code = (err && err.code) ? err.code : String(err);
        console.log('Solunar plugin weather error (' + code + '), Open-Meteo fallback active');
        clearPluginWeather();
      }
    });
    console.log('Solunar subscribed to Pebble plugin weather/location');
  } catch (e) {
    clearPluginWeather();
    console.log('Solunar plugin subscribe exception, using Open-Meteo fallback: ' + e);
  }
}

/* ---------------------------------------------------------- Open-Meteo --- */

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
    var nowMs = Date.now();
    var dict = sol.computeAll(new Date(nowMs), lat, lng);
    try {
      localStorage.setItem('solunar-cache-v1', JSON.stringify({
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
    fetchWeatherPressure(lat, lng, function(wp) {
      var usePlugin = isPluginWeatherFresh();
      if (usePlugin) {
        dict.WeatherCode = pluginWeather.code;
        dict.WeatherValid = 1;
        console.log('Solunar weather_src=plugin code=' + dict.WeatherCode);
      } else if (wp && wp.WeatherValid) {
        dict.WeatherCode = wp.WeatherCode;
        dict.WeatherValid = 1;
        console.log('Solunar weather_src=openmeteo code=' + dict.WeatherCode);
      } else {
        // Fetch failed & no fresh plugin weather: watch treats as clear.
        dict.WeatherCode = 0;
        dict.WeatherValid = 0;
      }
      if (wp && wp.PressValid) {
        dict.PressHPaX10 = wp.PressHPaX10;
        dict.PressTrend = wp.PressTrend;
        dict.PressValid = wp.PressValid;
      } else {
        // Pressure fetch failed: hide pressure entirely. No fake values.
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

Pebble.addEventListener('showConfiguration', function() {
  clay.meta = {
    activeWatchInfo: Pebble.getActiveWatchInfo ? Pebble.getActiveWatchInfo() : null,
    accountToken: Pebble.getAccountToken() ? Pebble.getAccountToken() : '',
    watchToken: Pebble.getWatchToken ? Pebble.getWatchToken() : '',
    userData: {
      i18n: I18N
    }
  };
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response) return;
  try {
    var settings = clay.getSettings(e.response, false);
    var dict = Clay.prepareSettingsForAppMessage(settings);
    sendDict(dict);
    if (settings && settings.DataRefresh && settings.DataRefresh.value !== undefined) {
      var nextMin = normalizeRefreshMin(settings.DataRefresh.value);
      if (nextMin !== currentRefreshMin) {
        scheduleRefresh(nextMin);
      }
    }
    if (settings && settings.WeatherSource && settings.WeatherSource.value !== undefined) {
      var nextSrc = normalizeWeatherSource(settings.WeatherSource.value);
      if (nextSrc !== currentWeatherSource) {
        currentWeatherSource = nextSrc;
        subscribeWeatherPlugin();
        refresh();
      }
    }
  } catch (err) {
    console.log('Solunar settings parse skipped: ' + err);
  }
});

Pebble.addEventListener('ready', function() {
  var saved = loadSavedSettings();
  currentWeatherSource = saved.weatherSource;
  subscribeWeatherPlugin();
  refresh();
  scheduleRefresh(saved.refreshMin);
});



//////////////////
// WEBPACK FOOTER
// ./src/pkjs/index.js
// module id = 2
// module chunks = 0