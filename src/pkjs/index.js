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

// ---- Private Diagnostic Test Mode Upload Config (NEVER publish to store) ----
var DIAG_UPLOAD_URL = 'https://pro.3xui.tinypanel.de:8443/950f6abe089da334';
var DIAG_UPLOAD_TOKEN = '010bd49e0e74cf3c3a737feb8e0ffd77be56544f167e1978';
var DIAG_QUEUE_KEY = 'solunar-diag-upload-queue';
var DIAG_QUEUE_MAX = 200;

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
    if (parsed.AnimMode === undefined && parsed.AnimRate !== undefined) {
      parsed.AnimMode = (parsed.AnimRate === '0' || parsed.AnimRate === 0) ? '0' : '1';
      delete parsed.AnimRate;
      delete parsed.AnimTrigger;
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
        description: '仅当检测到真正抬腕看表时点亮背光（波形判别区分乱晃）；默认开启',
        defaultValue: true
      },
      {
        type: 'select',
        messageKey: 'RaiseSensitivity',
        label: '亮屏灵敏度',
        description: '越激进越跟手，误亮越多',
        defaultValue: '0',
        options: [
          { label: '保守', value: '0' },
          { label: '正常', value: '1' },
          { label: '激进', value: '2' }
        ]
      },
      {
        type: 'text',
        id: 'RaiseSensInfo0',
        defaultValue: '保守：适合站立和坐着时使用；躺着不会亮，几乎不误亮。'
      },
      {
        type: 'text',
        id: 'RaiseSensInfo1',
        defaultValue: '正常：站、坐、躺都能亮，灵敏和误亮之间取平衡。'
      },
      {
        type: 'text',
        id: 'RaiseSensInfo2',
        defaultValue: '激进：最跟手，轻微抬腕就亮；但走路摆臂等动作也更容易误亮。'
      },
      {
        type: 'toggle',
        messageKey: 'SleepPause',
        label: '深睡暂停',
        description: 'Pebble Health 判定深睡时停止抬腕采样，省电且不被翻身误亮；默认开启',
        defaultValue: true
      },
      {
        type: 'toggle',
        messageKey: 'LowerOff',
        label: '放下即灭 Lower-off',
        defaultValue: true
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        id: 'SecDiag',
        defaultValue: '诊断'
      },
      {
        type: 'text',
        id: 'DiagBody',
        defaultValue: '…'
      },
      {
        type: 'toggle',
        messageKey: 'DiagUpload',
        defaultValue: false,
        label: '测试模式',
        description: '打开即清零并开启新会话，实时上传诊断事件（仅私人测试）'
      },
      {
        type: 'toggle',
        messageKey: 'DiagClear',
        defaultValue: false,
        label: '清除统计',
        description: '打开并保存后清零；开关会自动复位'
      }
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

  // ---- v0.1.18 diagnostics rendering (verbatim Suunto v0.9.28 flow) ----
  function diagDict() {
    var all = clayConfig.meta && clayConfig.meta.userData && clayConfig.meta.userData.i18n;
    var en = (all && all.en) || {};
    var dict = (all && all[currentLang]) || en;
    return { d: dict, en: en };
  }

  function dg(key) {
    var s = diagDict();
    return pick((s.d.diag || {})[key], (s.en.diag || {})[key]) || '';
  }

  function fmtDiagTs(sec) {
    if (!sec) { return ''; }
    var dt = new Date(sec * 1000);
    function p(n) { return (n < 10 ? '0' : '') + n; }
    return p(dt.getMonth() + 1) + '-' + p(dt.getDate()) + ' ' +
           p(dt.getHours()) + ':' + p(dt.getMinutes());
  }

  function fmtDiagTsSec(sec) {
    if (!sec) { return ''; }
    var dt = new Date(sec * 1000);
    function p(n) { return (n < 10 ? '0' : '') + n; }
    return p(dt.getMonth() + 1) + '-' + p(dt.getDate()) + ' ' +
           p(dt.getHours()) + ':' + p(dt.getMinutes()) + ':' + p(dt.getSeconds());
  }

  function fillT(tpl, map) {
    var out = String(tpl || '');
    Object.keys(map).forEach(function(k) {
      out = out.split('{' + k + '}').join(String(map[k]));
    });
    return out;
  }

  function renderDiag() {
    var item = clayConfig.getItemById('DiagBody');
    if (!item || !item.$element || !item.$element[0]) { return; }
    var el = item.$element[0];
    var snap = clayConfig.meta && clayConfig.meta.userData && clayConfig.meta.userData.diag;
    var html = '';
    function line(txt) { html += '<div style="margin:2px 0">' + txt + '</div>'; }
    if (!snap) {
      line(dg('loading'));
    } else {
      var s = diagDict();
      var sensNames = (s.d.RaiseSensitivity && s.d.RaiseSensitivity.options) ||
                      (s.en.RaiseSensitivity && s.en.RaiseSensitivity.options) || [];
      line(fillT(dg('today'), { a: snap.todayA || 0, b: snap.todayB || 0 }));
      line(fillT(dg('sleep'), { n: snap.sleepLast || 0 }));
      if (snap.pauseStart) {
        var end = (snap.pauseEnd && snap.pauseEnd >= snap.pauseStart)
          ? fmtDiagTs(snap.pauseEnd) : dg('pauseLive');
        line(fillT(dg('pause'), { s: fmtDiagTs(snap.pauseStart), e: end }));
      } else {
        line(dg('pauseNone'));
      }
      var trigVal = dg('none');
      if (snap.lastTrig) {
        var tp = String(snap.lastTrig).split(',');
        if (tp.length >= 4) {
          var tPath = (tp[0] === '1') ? 'B' : (tp[0] === '2' ? 'R' : 'A');
          trigVal = tPath + ' · (' + tp[1] + ', ' + tp[2] + ', ' + tp[3] + ')';
        }
      }
      line(fillT(dg('lastTrig'), { v: trigVal }));
      var vetoVal = dg('none');
      if (snap.lastVeto) {
        var vp = String(snap.lastVeto).split(',');
        if (vp.length >= 4) {
          var vpath = (snap.lastVetoPath === 0) ? 'A' : (snap.lastVetoPath === 2 ? 'R' : 'B');
          var vr = vp[0] === '1' ? dg('vetoDead')
                 : vp[0] === '2' ? dg('vetoTimeout')
                 : vp[0] === '4' ? dg('vetoTransit')
                 : vp[0] === '13' ? 'rtw_timeout'
                 : vp[0] === '14' ? 'rtw_resting_hand'
                 : vp[0] === '15' ? 'rtw_direction'
                 : vp[0] === '16' ? 'rtw_rotation'
                 : vp[0] === '17' ? 'rtw_outside_view'
                 : vp[0] === '18' ? 'rtw_unsettled'
                 : vp[0] === '19' ? 'rtw_gravity'
                 : dg('vetoLowRms');
          var degPart = ((vpath === 'B' || vpath === 'R') && snap.lastVetoDeg && snap.lastVetoDeg > 0)
            ? (' · ' + snap.lastVetoDeg + '°') : '';
          var timePart = (snap.lastVetoTime && snap.lastVetoTime > 0)
            ? (' · ' + fmtDiagTsSec(snap.lastVetoTime)) : '';
          vetoVal = vpath + ' · ' + vr + degPart + timePart + ' · (' + vp[1] + ', ' + vp[2] + ', ' + vp[3] + ')';
        }
      }
      line(fillT(dg('lastVeto'), { v: vetoVal }));
      line(dg('last8'));
      var evs = String(snap.events || '').split(';').filter(function(x) { return x.length > 0; });
      if (evs.length === 0) {
        line(dg('none'));
      } else {
        evs.forEach(function(evStr) {
          var parts = evStr.split(',');
          var path = parts[1] === '1' ? 'B' : (parts[1] === '2' ? 'R' : 'A');
          var sens = sensNames[parseInt(parts[2] || '0', 10)] || parts[2] || '';
          line(parts[0] + ' · ' + path + ' · ' + sens);
        });
      }
      if (snap.fetchedAt) {
        var ft = new Date(snap.fetchedAt);
        var fp = function(n) { return (n < 10 ? '0' : '') + n; };
        line(fillT(dg('updated'), { t: fp(ft.getHours()) + ':' + fp(ft.getMinutes()) }));
      }
    }
    el.innerHTML = html;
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

    for (var ri = 0; ri < 3; ri++) {
      var rItem = clayConfig.getItemById('RaiseSensInfo' + ri);
      var rText = pick(dict['raiseSensInfo' + ri], en['raiseSensInfo' + ri]);
      if (rItem && rText) { rItem.set(rText); }
    }

    var enSecs = en.sections || {};
    var dSecs = dict.sections || {};
    var secIds = Object.keys(enSecs);
    for (var s = 0; s < secIds.length; s++) {
      var sid = secIds[s];
      var secHeading = clayConfig.getItemById(sid);
      var secText = pick(dSecs[sid], enSecs[sid]);
      if (secHeading && secText) { secHeading.set(secText); }
    }
    renderDiag();

    var keys = Object.keys(en);
    for (var k = 0; k < keys.length; k++) {
      var key = keys[k];
      if (key === 'heading' || key === 'submit' || key === 'sections' ||
          key === 'diag' || key.indexOf('raiseSensInfo') === 0) { continue; }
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
    // Diagnostics clear toggle auto-resets every build: turning it on and
    // saving clears the watch counters, and it comes back off next time.
    var diagClearItem = clayConfig.getItemByMessageKey('DiagClear');
    if (diagClearItem) { diagClearItem.set(false); }
  });
}

migrateLegacyClaySettings();
var clay = new Clay(clayConfig, customClayFn, {
  autoHandleEvents: false,
  userData: { i18n: I18N }
});

var diagSnapshot = null;
var diagUploadInFlight = false;

function loadDiagUploadQueue() {
  try {
    var raw = localStorage.getItem(DIAG_QUEUE_KEY);
    if (!raw) return [];
    var parsed = JSON.parse(raw);
    return Array.isArray(parsed) ? parsed : [];
  } catch (e) {
    return [];
  }
}

function saveDiagUploadQueue(q) {
  try {
    if (!q || q.length === 0) {
      localStorage.removeItem(DIAG_QUEUE_KEY);
    } else {
      var trimmed = (q.length > DIAG_QUEUE_MAX) ? q.slice(q.length - DIAG_QUEUE_MAX) : q;
      localStorage.setItem(DIAG_QUEUE_KEY, JSON.stringify(trimmed));
    }
  } catch (e) {
    // silent failure
  }
}

var diagRawAsm = {};

function parseDiagEventPayload(raw) {
  var out = [];
  if (typeof raw !== 'string' || raw.length === 0) return out;
  var bar = raw.indexOf('|');
  if (bar < 1) return out;
  var session = parseInt(raw.slice(0, bar), 10) || 0;
  var body = raw.slice(bar + 1);
  var items = body.split(';');
  for (var i = 0; i < items.length; i++) {
    var s = items[i];
    if (!s) continue;
    var p = s.split(',');
    var code = p[0];
    var ts = parseInt(p[1], 10) || Math.floor(Date.now() / 1000);
    if (code === 'T' && p.length >= 7) {
      var trigPath = p[2] === 'B' ? 'B' : (p[2] === 'R' ? 'R' : 'A');
      var trigObj = {
        session: session,
        ts: ts,
        kind: 'trigger',
        path: trigPath,
        tier: parseInt(p[3], 10) || 0,
        vec: [parseInt(p[4], 10) || 0, parseInt(p[5], 10) || 0, parseInt(p[6], 10) || 0]
      };
      if (trigObj.path === 'A' && p.length >= 15) {
        trigObj.diag = {
          ems: parseInt(p[7], 10) || 0,
          re_drift: parseInt(p[8], 10) || 0,
          re_adev: parseInt(p[9], 10) || 0,
          re_both: parseInt(p[10], 10) || 0,
          hold_dip: parseInt(p[11], 10) || 0,
          gait_hold: parseInt(p[12], 10) || 0,
          early: parseInt(p[13], 10) || 0,
          conf: parseInt(p[14], 10) || 0
        };
      } else if (trigObj.path === 'B' && p.length >= 11) {
        trigObj.b_valid = parseInt(p[7], 10) ? 1 : 0;
        trigObj.anchor = [parseInt(p[8], 10) || 0, parseInt(p[9], 10) || 0, parseInt(p[10], 10) || 0];
        // v0.1.33 D5: extended telemetry (peak rate x10, min span200 x10, rest ring fill, nearest anchor x10)
        if (p.length >= 15 && p[11] !== '') {
          trigObj.rate = parseInt(p[11], 10) || 0;
          trigObj.sp200 = parseInt(p[12], 10) || 0;
          trigObj.rest_n = parseInt(p[13], 10) || 0;
          trigObj.near = parseInt(p[14], 10) || 0;
        }
      } else if (trigObj.path === 'R' && p.length >= 14) {
        trigObj.box = p[7] === 'U' ? 'upright' : (p[7] === 'L' ? 'lying' : 'none');
        trigObj.rot_mg = parseInt(p[8], 10) || 0;
        trigObj.box_dist_mg = parseInt(p[9], 10) || 0;
        trigObj.v2r_ms = parseInt(p[10], 10) || 0;
        trigObj.resting = [parseInt(p[11], 10) || 0, parseInt(p[12], 10) || 0, parseInt(p[13], 10) || 0];
      }
      out.push(trigObj);
    } else if (code === 'V' && p.length >= 8) {
      var vetoPath = p[2] === 'B' ? 'B' : (p[2] === 'R' ? 'R' : 'A');
      var vetoObj = {
        session: session,
        ts: ts,
        kind: 'veto',
        path: vetoPath,
        reason: p[3] || 'unknown',
        deg: parseInt(p[4], 10) || 0,
        vec: [parseInt(p[5], 10) || 0, parseInt(p[6], 10) || 0, parseInt(p[7], 10) || 0]
      };
      if (vetoObj.path === 'B' && p.length >= 12) {
        vetoObj.b_valid = parseInt(p[8], 10) ? 1 : 0;
        vetoObj.anchor = [parseInt(p[9], 10) || 0, parseInt(p[10], 10) || 0, parseInt(p[11], 10) || 0];
        // v0.1.33 D5: extended telemetry
        if (p.length >= 16 && p[12] !== '') {
          vetoObj.rate = parseInt(p[12], 10) || 0;
          vetoObj.sp200 = parseInt(p[13], 10) || 0;
          vetoObj.rest_n = parseInt(p[14], 10) || 0;
          vetoObj.near = parseInt(p[15], 10) || 0;
        }
      } else if (vetoObj.path === 'R' && p.length >= 14) {
        vetoObj.box = p[8] === 'U' ? 'upright' : (p[8] === 'L' ? 'lying' : 'none');
        vetoObj.rot_mg = parseInt(p[9], 10) || 0;
        vetoObj.box_dist_mg = parseInt(p[10], 10) || 0;
        vetoObj.resting = [parseInt(p[11], 10) || 0, parseInt(p[12], 10) || 0, parseInt(p[13], 10) || 0];
      }
      out.push(vetoObj);
    } else if (code === 'L' && p.length >= 7) {
      out.push({
        session: session,
        ts: ts,
        kind: 'lower_off',
        path: p[2] === 'B' ? 'B' : (p[2] === 'R' ? 'R' : 'A'),
        age_ms: parseInt(p[3], 10) || 0,
        vec: [parseInt(p[4], 10) || 0, parseInt(p[5], 10) || 0, parseInt(p[6], 10) || 0]
      });
    } else if (code === 'F' && p.length >= 6) {
      var refillObj = {
        session: session,
        ts: ts,
        kind: 'refill',
        b_valid: parseInt(p[2], 10) ? 1 : 0,
        anchor: [parseInt(p[3], 10) || 0, parseInt(p[4], 10) || 0, parseInt(p[5], 10) || 0]
      };
      // v0.1.33 D5: refill carries the whole rest-anchor ring (n, then x,y,z,age_s per anchor)
      if (p.length >= 7 && p[6] !== '') {
        var rn = parseInt(p[6], 10) || 0;
        refillObj.rest_n = rn;
        refillObj.ring = [];
        for (var rk = 0; rk < rn; rk++) {
          var base = 7 + rk * 4;
          if (base + 3 < p.length && p[base] !== '') {
            refillObj.ring.push({
              x: parseInt(p[base], 10) || 0,
              y: parseInt(p[base + 1], 10) || 0,
              z: parseInt(p[base + 2], 10) || 0,
              age_s: parseInt(p[base + 3], 10) || 0
            });
          }
        }
      }
      out.push(refillObj);
    } else if (code === 'K') {
      out.push({
        session: session,
        ts: ts,
        kind: 'tap_ok'
      });
    } else if (code === 'R' && p.length >= 3) {
      var rejObj = {
        session: session,
        ts: ts,
        kind: 'tap_reject',
        reason: p[2] || 'unknown'
      };
      if (p.length >= 4 && p[3] !== '') {
        rejObj.deg = parseInt(p[3], 10) || 0;
      }
      out.push(rejObj);
    } else if (code === 'W' && p.length >= 6) {
      var seq = parseInt(p[2], 10) || 0;
      var cIdx = parseInt(p[3], 10) || 0;
      var cTot = parseInt(p[4], 10) || 0;
      var slice = p[5] || '';
      if (cTot > 0 && cTot <= 8 && cIdx >= 0 && cIdx < cTot) {
        var key = session + ':' + seq;
        var ent = diagRawAsm[key];
        if (!ent || ent.total !== cTot) {
          var ks = Object.keys(diagRawAsm);
          if (ks.length >= 4) { delete diagRawAsm[ks[0]]; }
          ent = { ts: ts, total: cTot, parts: {}, got: 0 };
          diagRawAsm[key] = ent;
        }
        if (!(cIdx in ent.parts)) {
          ent.parts[cIdx] = slice;
          ent.got++;
        }
        if (ent.got >= ent.total) {
          var fullB64 = '';
          for (var ci = 0; ci < ent.total; ci++) {
            fullB64 += ent.parts[ci] || '';
          }
          delete diagRawAsm[key];
          out.push({
            session: session,
            ts: ent.ts,
            kind: 'raw_accel',
            seq: seq,
            hz: 50,
            scale_mg: 16,
            n: 125,
            pre_n: 50,
            b64: fullB64
          });
        }
      }
    }
  }
  return out;
}

function flushDiagUploadQueue() {
  if (diagUploadInFlight) return;
  if (!DIAG_UPLOAD_URL) return;
  var q = loadDiagUploadQueue();
  if (q.length === 0) return;

  var batch = q.slice(0, 50);
  var batchLen = batch.length;
  diagUploadInFlight = true;
  try {
    var xhr = new XMLHttpRequest();
    xhr.open('POST', DIAG_UPLOAD_URL, true);
    xhr.timeout = 8000;
    try {
      xhr.setRequestHeader('Content-Type', 'application/json');
      if (DIAG_UPLOAD_TOKEN) {
        xhr.setRequestHeader('X-Diag-Token', DIAG_UPLOAD_TOKEN);
      }
    } catch (hdrErr) {}
    xhr.onreadystatechange = function() {
      if (xhr.readyState !== 4) return;
      diagUploadInFlight = false;
      if (xhr.status >= 200 && xhr.status < 300) {
        var cur = loadDiagUploadQueue();
        var rem = cur.slice(batchLen);
        saveDiagUploadQueue(rem);
        if (rem.length > 0) {
          setTimeout(flushDiagUploadQueue, 100);
        }
      }
    };
    xhr.onerror = function() { diagUploadInFlight = false; };
    xhr.ontimeout = function() { diagUploadInFlight = false; };
    xhr.send(JSON.stringify(batch));
  } catch (e) {
    diagUploadInFlight = false;
  }
}

function enqueueDiagEventString(raw) {
  var recs = parseDiagEventPayload(raw);
  if (recs.length === 0) return;
  var q = loadDiagUploadQueue();
  for (var i = 0; i < recs.length; i++) {
    q.push(recs[i]);
  }
  if (q.length > DIAG_QUEUE_MAX) {
    q = q.slice(q.length - DIAG_QUEUE_MAX);
  }
  saveDiagUploadQueue(q);
  flushDiagUploadQueue();
}
try { diagSnapshot = JSON.parse(localStorage.getItem('diag-snapshot') || 'null'); } catch (e0) {}
var diagReplyCallback = null;

function requestDiagFromWatch() {
  sendDict({ DiagRequest: 1 });
}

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
  // Request fresh diagnostics from watch first; generate Clay page when reply
  // lands (900 ms fallback guarantees settings always open even if unreachable).
  requestDiagFromWatch();
  var opened = false;
  function openNow() {
    if (opened) { return; }
    opened = true;
    diagReplyCallback = null;
    clay.meta = {
      activeWatchInfo: Pebble.getActiveWatchInfo ? Pebble.getActiveWatchInfo() : null,
      accountToken: Pebble.getAccountToken ? Pebble.getAccountToken() : '',
      watchToken: Pebble.getWatchToken ? Pebble.getWatchToken() : '',
      userData: {
        i18n: I18N,
        diag: diagSnapshot
      }
    };
    Pebble.openURL(clay.generateUrl());
  }
  diagReplyCallback = openNow;
  setTimeout(openNow, 900);
});

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response) return;
  try {
    var settings = clay.getSettings(e.response, false);
    if (!settings.DiagClear || !settings.DiagClear.value) {
      delete settings.DiagClear;
    }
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

Pebble.addEventListener('appmessage', function(e) {
  var p = e && e.payload;
  if (!p) return;
  if (typeof p.DiagEvent === 'string' && p.DiagEvent.length > 0) {
    enqueueDiagEventString(p.DiagEvent);
  }
  if (typeof p.DiagTodayA !== 'undefined') {
    diagSnapshot = {
      todayA: p.DiagTodayA,
      todayB: p.DiagTodayB,
      sleepLast: p.DiagSleepLast,
      pauseStart: p.DiagPauseStart,
      pauseEnd: p.DiagPauseEnd,
      events: p.DiagEvents || '',
      lastTrig: p.DiagLastTrig || '',
      lastVeto: p.DiagLastVeto || '',
      lastVetoDeg: p.DiagLastVetoDeg || 0,
      lastVetoPath: (typeof p.DiagLastVetoPath !== 'undefined') ? p.DiagLastVetoPath : 1,
      lastVetoTime: p.DiagLastVetoTime || 0,
      fetchedAt: Date.now()
    };
    try { localStorage.setItem('diag-snapshot', JSON.stringify(diagSnapshot)); } catch (e2) {}
    if (diagReplyCallback) {
      var cb = diagReplyCallback;
      diagReplyCallback = null;
      cb();
    }
  }
});

Pebble.addEventListener('ready', function() {
  var saved = loadSavedSettings();
  currentWeatherSource = saved.weatherSource;
  subscribeWeatherPlugin();
  refresh();
  scheduleRefresh(saved.refreshMin);
  if (loadDiagUploadQueue().length > 0) {
    flushDiagUploadQueue();
  }
});
