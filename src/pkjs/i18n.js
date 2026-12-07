// Multilingual dictionary (14 languages) for Solunar Cove Clay settings.
// Mirrors Suunto Core Like's i18n architecture and reuses identical terminology
// for Smart Raise Light, Raise Sensitivity, Deep-Sleep Pause, and Diagnostics.
// English ('en') is the canonical fallback for any missing string.

'use strict';

var LANG_OPTIONS = [
  {
    "label": "简体中文",
    "value": "zh"
  },
  {
    "label": "繁體中文",
    "value": "zh-TW"
  },
  {
    "label": "English",
    "value": "en"
  },
  {
    "label": "日本語",
    "value": "ja"
  },
  {
    "label": "한국어",
    "value": "ko"
  },
  {
    "label": "Deutsch",
    "value": "de"
  },
  {
    "label": "Français",
    "value": "fr"
  },
  {
    "label": "Español",
    "value": "es"
  },
  {
    "label": "Italiano",
    "value": "it"
  },
  {
    "label": "Português",
    "value": "pt"
  },
  {
    "label": "Nederlands",
    "value": "nl"
  },
  {
    "label": "Русский",
    "value": "ru"
  },
  {
    "label": "Suomi",
    "value": "fi"
  },
  {
    "label": "Polski",
    "value": "pl"
  }
];

var I18N = {
  "zh": {
    "heading": "Solunar Cove 设置",
    "submit": "保存",
    "raiseSensInfo0": "保守：适合站立和坐着时使用；躺着不会亮，几乎不误亮。",
    "raiseSensInfo1": "正常：站、坐、躺都能亮，灵敏和误亮之间取平衡。",
    "raiseSensInfo2": "激进：最跟手，轻微抬腕就亮；但走路摆臂等动作也更容易误亮。",
    "sections": {
      "SecDisplay": "显示",
      "SecAnim": "动画",
      "SecRaiseLight": "抬腕亮屏",
      "SecData": "数据",
      "SecDiag": "诊断"
    },
    "Lang": {
      "label": "语言 / Language",
      "description": "同时设置本菜单与手表详情页、状态栏的显示语言"
    },
    "Invert": {
      "label": "反色",
      "description": "仅作用于底部状态栏与详情页文字区；像素场景保持彩色"
    },
    "PressureShow": {
      "label": "气压显示",
      "description": "在详情页显示气压与近 3 小时趋势（获取失败时自动隐藏）"
    },
    "AnimMode": {
      "label": "动画",
      "description": "「仅看表时」在抬腕看表或交互时播放动画，放下手腕后自动静止省电；数据刷新不受影响",
      "options": [
        "仅看表时（默认）",
        "关闭"
      ]
    },
    "AnimDuration": {
      "label": "动画时长",
      "description": "每次看表或交互后动画播放的最长时长；到时自动静止省电，重新抬腕即再次播放",
      "options": [
        "5 秒",
        "8 秒（默认）",
        "15 秒",
        "直到放下手腕"
      ]
    },
    "SmartRaiseLight": {
      "label": "智能抬腕亮屏",
      "description": "仅当检测到真正抬腕看表时点亮背光（波形判别区分乱晃）；默认开启"
    },
    "RaiseSensitivity": {
      "label": "亮屏灵敏度",
      "options": [
        "保守",
        "正常",
        "激进"
      ],
      "description": "越激进越跟手，误亮越多"
    },
    "SleepPause": {
      "label": "深睡暂停",
      "description": "Pebble Health 判定深睡时停止抬腕采样，省电且不被翻身误亮；默认开启"
    },
    "LowerOff": {
      "label": "放下即灭 Lower-off"
    },
    "WeatherSource": {
      "label": "天气来源",
      "description": "「自动」优先读取 Pebble 天气插件，不可用时自动回退 Open-Meteo；气压与 3 小时趋势由 Open-Meteo 补齐",
      "options": [
        "自动（优先 Pebble 插件）",
        "仅 Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "数据刷新间隔",
      "description": "天气、气压与鱼讯数据的重算与拉取周期",
      "options": [
        "每 15 分钟",
        "每 30 分钟（默认）",
        "每 60 分钟"
      ]
    },
    "DiagUpload": {
      "label": "测试模式",
      "description": "打开即清零并开启新会话，实时上传诊断事件（私人测试）"
    },
    "DiagClear": {
      "label": "清除统计",
      "description": "打开并保存后清零；开关会自动复位"
    },
    "diag": {
      "loading": "正在从手表读取…",
      "today": "今日亮屏：A 路 {a} 次 · B 路 {b} 次",
      "sleep": "最近一次睡眠期间亮屏：{n} 次",
      "pause": "深睡暂停：{s} → {e}",
      "pauseLive": "进行中",
      "pauseNone": "深睡暂停：尚无记录",
      "last8": "最近 8 次触发（新→旧）：",
      "none": "（暂无记录）",
      "updated": "数据更新于 {t}",
      "lastTrig": "最近触发矢量：{v}",
      "lastVeto": "最近否决：{v}",
      "vetoDead": "死静止",
      "vetoTimeout": "超时",
      "vetoLowRms": "微颤不足",
      "vetoTransit": "过境"
    }
  },
  "zh-TW": {
    "heading": "Solunar Cove 設定",
    "submit": "儲存",
    "raiseSensInfo0": "保守：適合站立與坐著時使用；躺著不會亮，幾乎不誤亮。",
    "raiseSensInfo1": "正常：站、坐、躺都能亮，靈敏與誤亮之間取平衡。",
    "raiseSensInfo2": "激進：最跟手，輕微抬腕就亮；但走路擺臂等動作也更容易誤亮。",
    "sections": {
      "SecDisplay": "顯示",
      "SecAnim": "動畫",
      "SecRaiseLight": "抬腕亮屏",
      "SecData": "資料",
      "SecDiag": "診斷"
    },
    "Lang": {
      "label": "語言 / Language",
      "description": "同時設定本選單與手錶詳情頁、狀態列的顯示語言"
    },
    "Invert": {
      "label": "反色",
      "description": "僅套用於底部狀態列與詳情頁文字區；像素場景維持彩色"
    },
    "PressureShow": {
      "label": "氣壓顯示",
      "description": "在詳情頁顯示氣壓與近 3 小時趨勢（取得失敗時自動隱藏）"
    },
    "AnimMode": {
      "label": "動畫",
      "description": "「僅看錶時」在抬腕看錶或互動時播放動畫，放下手腕後自動靜止省電；資料更新不受影響",
      "options": [
        "僅看錶時（預設）",
        "關閉"
      ]
    },
    "AnimDuration": {
      "label": "動畫時長",
      "description": "每次看錶或互動後動畫播放的最長時長；到時自動靜止省電，重新抬腕即再次播放",
      "options": [
        "5 秒",
        "8 秒（預設）",
        "15 秒",
        "直到放下手腕"
      ]
    },
    "SmartRaiseLight": {
      "label": "智慧抬腕亮屏",
      "description": "僅在偵測到真正抬腕看錶時點亮背光（波形判別區分亂晃）；預設開啟"
    },
    "RaiseSensitivity": {
      "label": "亮屏靈敏度",
      "options": [
        "保守",
        "正常",
        "激進"
      ],
      "description": "越激進越跟手，誤亮越多"
    },
    "SleepPause": {
      "label": "深睡暫停",
      "description": "Pebble Health 判定深睡時停止抬腕採樣，省電且不被翻身誤亮；預設開啟"
    },
    "WeatherSource": {
      "label": "天氣來源",
      "description": "「自動」優先讀取 Pebble 天氣外掛，不可用時自動回退 Open-Meteo；氣壓與 3 小時趨勢由 Open-Meteo 補齊",
      "options": [
        "自動（優先 Pebble 外掛）",
        "僅 Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "資料更新間隔",
      "description": "天氣、氣壓與魚訊資料的重算與抓取週期",
      "options": [
        "每 15 分鐘",
        "每 30 分鐘（預設）",
        "每 60 分鐘"
      ]
    },
    "DiagUpload": {
      "label": "測試模式",
      "description": "打開即清零並開啟新會話，即時上傳診斷事件（私人測試）"
    },
    "DiagClear": {
      "label": "清除統計",
      "description": "打開並儲存後清零；開關會自動復位"
    },
    "diag": {
      "loading": "正在從手錶讀取…",
      "today": "今日亮屏：A 路 {a} 次 · B 路 {b} 次",
      "sleep": "最近一次睡眠期間亮屏：{n} 次",
      "pause": "深睡暫停：{s} → {e}",
      "pauseLive": "進行中",
      "pauseNone": "深睡暫停：尚無記錄",
      "last8": "最近 8 次觸發（新→舊）：",
      "none": "（暫無記錄）",
      "updated": "資料更新於 {t}",
      "lastTrig": "最近觸發矢量：{v}",
      "lastVeto": "最近否決：{v}",
      "vetoDead": "死靜止",
      "vetoTimeout": "逾時",
      "vetoLowRms": "微顫不足",
      "vetoTransit": "過境"
    }
  },
  "en": {
    "heading": "Solunar Cove Settings",
    "submit": "Save",
    "raiseSensInfo0": "Conservative: best for standing and sitting; will not light when lying down, and almost never false-lights.",
    "raiseSensInfo1": "Normal: works standing, sitting, and lying down — a balance of responsiveness and false-light control.",
    "raiseSensInfo2": "Aggressive: lights on the slightest raise; arm swings and similar motion may also false-light it.",
    "sections": {
      "SecDisplay": "Display",
      "SecAnim": "Animation",
      "SecRaiseLight": "Raise Light",
      "SecData": "Data",
      "SecDiag": "Diagnostics"
    },
    "Lang": {
      "label": "Language",
      "description": "Changes the language for this settings menu and the watch detail page & status"
    },
    "Invert": {
      "label": "Invert colors",
      "description": "Affects the bottom bar and detail page text area only; the pixel scene stays colored"
    },
    "PressureShow": {
      "label": "Show pressure",
      "description": "Show barometric pressure and 3h trend on the detail page (hidden automatically when unavailable)"
    },
    "AnimMode": {
      "label": "Animation",
      "description": "While looking plays animation only while viewing or interacting with the watch and freezes when lowered to save battery; data refreshes continue normally",
      "options": [
        "While looking (Default)",
        "Off"
      ]
    },
    "AnimDuration": {
      "label": "Animation length",
      "description": "Maximum duration per viewing or interaction before freezing to save battery; raise wrist again to replay",
      "options": [
        "5 seconds",
        "8 seconds (Default)",
        "15 seconds",
        "Until you look away"
      ]
    },
    "SmartRaiseLight": {
      "label": "Smart Raise Light",
      "description": "Lights the backlight only on a true wrist-raise-to-view (waveform-verified); on by default"
    },
    "RaiseSensitivity": {
      "label": "Raise Sensitivity",
      "options": [
        "Conservative",
        "Normal",
        "Aggressive"
      ],
      "description": "More aggressive = more responsive, more false lights"
    },
    "SleepPause": {
      "label": "Pause in deep sleep",
      "description": "Stops raise detection while Pebble Health reports deep sleep — saves battery and prevents roll-over false lights; on by default"
    },
    "LowerOff": {
      "label": "放下即灭 Lower-off"
    },
    "WeatherSource": {
      "label": "Weather source",
      "description": "Auto uses Pebble weather plugins first and falls back to Open-Meteo when unavailable; pressure & 3h trend always use Open-Meteo",
      "options": [
        "Auto (Plugin first)",
        "Open-Meteo only"
      ]
    },
    "DataRefresh": {
      "label": "Data refresh",
      "description": "How often weather, pressure and solunar data refresh",
      "options": [
        "Every 15 min",
        "Every 30 min (Default)",
        "Every 60 min"
      ]
    },
    "DiagUpload": {
      "label": "Test Mode",
      "description": "Resets counters, starts a new session, and uploads diag events live"
    },
    "DiagClear": {
      "label": "Clear statistics",
      "description": "Turn on and save to reset; the toggle resets itself"
    },
    "diag": {
      "loading": "Reading from watch…",
      "today": "Lights today: Path A {a} · Path B {b}",
      "sleep": "Lights during last sleep: {n}",
      "pause": "Deep-sleep pause: {s} → {e}",
      "pauseLive": "ongoing",
      "pauseNone": "Deep-sleep pause: no record yet",
      "last8": "Last 8 activations (newest first):",
      "none": "(none yet)",
      "updated": "Data updated at {t}",
      "lastTrig": "Last trigger: {v}",
      "lastVeto": "Last veto: {v}",
      "vetoDead": "Dead-still",
      "vetoTimeout": "Timeout",
      "vetoLowRms": "Low tremor",
      "vetoTransit": "Transit"
    }
  },
  "ja": {
    "heading": "Solunar Cove 設定",
    "submit": "保存",
    "raiseSensInfo0": "控えめ：立ち・座り姿勢向け。寝た姿勢では点灯せず、誤点灯もほぼありません。",
    "raiseSensInfo1": "標準：立ち・座り・寝た姿勢すべてで点灯。反応と誤点灯抑制のバランス型。",
    "raiseSensInfo2": "積極：わずかな腕上げでも点灯。腕の振りなどでも誤点灯しやすくなります。",
    "sections": {
      "SecDisplay": "表示",
      "SecAnim": "アニメーション",
      "SecRaiseLight": "手首上げライト",
      "SecData": "データ",
      "SecDiag": "診断"
    },
    "Lang": {
      "label": "言語 / Language",
      "description": "この設定画面とウォッチ側の詳細ページ・ステータス表示の言語を切り替えます"
    },
    "Invert": {
      "label": "色反転",
      "description": "下部バーと詳細ページの文字エリアのみ反転します。ピクセル風景はカラーのままです"
    },
    "PressureShow": {
      "label": "気圧を表示",
      "description": "詳細ページに気圧と3時間トレンドを表示します（取得失敗時は自動で非表示）"
    },
    "AnimMode": {
      "label": "アニメーション",
      "description": "「見ている間のみ」は時計を見ている間だけ再生し、腕を下げると静止して節電します。データ更新は通常どおり行われます",
      "options": [
        "見ている間のみ（初期値）",
        "オフ"
      ]
    },
    "AnimDuration": {
      "label": "再生時間",
      "description": "1回の閲覧や操作あたりの最大再生時間。到達すると静止して節電し、もう一度腕を上げると再開します",
      "options": [
        "5 秒",
        "8 秒（初期値）",
        "15 秒",
        "腕を下げるまで"
      ]
    },
    "SmartRaiseLight": {
      "label": "スマート手首上げライト",
      "description": "本当に腕を上げて見た時だけバックライトを点灯（波形判別で誤動作を防止）；初期値はオン"
    },
    "RaiseSensitivity": {
      "label": "ライト感度",
      "options": [
        "控えめ",
        "標準",
        "積極"
      ],
      "description": "積極ほど反応が速いが誤点灯も増えます"
    },
    "SleepPause": {
      "label": "深睡眠で一時停止",
      "description": "Pebble Health が深睡眠を検出している間は検知を停止。節電し、寝返りの誤点灯を防ぎます；初期値はオン"
    },
    "WeatherSource": {
      "label": "天気ソース",
      "description": "「自動」は Pebble 天気プラグインを優先し、利用できない場合は Open-Meteo に自動切替します。気圧と3時間トレンドは Open-Meteo から取得します",
      "options": [
        "自動（プラグイン優先）",
        "Open-Meteo のみ"
      ]
    },
    "DataRefresh": {
      "label": "データ更新間隔",
      "description": "天気・気圧・釣果データの再計算と取得の周期",
      "options": [
        "15 分ごと",
        "30 分ごと（初期値）",
        "60 分ごと"
      ]
    },
    "DiagUpload": {
      "label": "テストモード",
      "description": "オンで統計リセット＆新セッション開始、診断イベントを送信"
    },
    "DiagClear": {
      "label": "統計をクリア",
      "description": "オンにして保存するとリセット。トグルは自動でオフに戻ります"
    },
    "diag": {
      "loading": "時計から読み取り中…",
      "today": "今日の点灯：A経路 {a} 回 · B経路 {b} 回",
      "sleep": "前回の睡眠中の点灯：{n} 回",
      "pause": "深睡眠停止：{s} → {e}",
      "pauseLive": "継続中",
      "pauseNone": "深睡眠停止：記録なし",
      "last8": "最近8回のトリガー（新しい順）：",
      "none": "（記録なし）",
      "updated": "データ更新 {t}",
      "lastTrig": "直近の点灯ベクトル：{v}",
      "lastVeto": "直近の却下：{v}",
      "vetoDead": "完全静止",
      "vetoTimeout": "タイムアウト",
      "vetoLowRms": "微振動不足",
      "vetoTransit": "通過"
    }
  },
  "ko": {
    "heading": "Solunar Cove 설정",
    "submit": "저장",
    "raiseSensInfo0": "보수적: 서 있거나 앉아 있을 때 적합. 누운 자세에서는 켜지지 않고 오작동도 거의 없음.",
    "raiseSensInfo1": "보통: 서서/앉아서/누워서 모두 작동. 반응성과 오점등 억제의 균형.",
    "raiseSensInfo2": "적극적: 살짝만 들어도 켜짐. 걸을 때 팔 흔들림 등에서도 켜질 수 있음.",
    "sections": {
      "SecDisplay": "화면",
      "SecAnim": "애니메이션",
      "SecRaiseLight": "손목 들기 라이트",
      "SecData": "데이터",
      "SecDiag": "진단"
    },
    "Lang": {
      "label": "언어 / Language",
      "description": "이 설정 화면과 워치 상세 페이지 및 상태 표시 언어를 함께 변경합니다"
    },
    "Invert": {
      "label": "색상 반전",
      "description": "하단 바와 상세 페이지 텍스트 영역에만 적용되며 픽셀 배경은 컬러로 유지됩니다"
    },
    "PressureShow": {
      "label": "기압 표시",
      "description": "상세 페이지에 기압과 3시간 추세를 표시합니다(수신 실패 시 자동 숨김)"
    },
    "AnimMode": {
      "label": "애니메이션",
      "description": "「볼 때만」은 시계를 볼 때만 재생하고 손목을 내리면 정지해 배터리를 아낍니다. 데이터 갱신은 정상 유지됩니다",
      "options": [
        "볼 때만 (기본값)",
        "끄기"
      ]
    },
    "AnimDuration": {
      "label": "애니메이션 길이",
      "description": "한 번 보거나 조작할 때 최대 재생 시간입니다. 시간이 지나면 정지하고 다시 손목을 들면 재생됩니다",
      "options": [
        "5초",
        "8초 (기본값)",
        "15초",
        "손목을 내릴 때까지"
      ]
    },
    "SmartRaiseLight": {
      "label": "스마트 손목 들기 라이트",
      "description": "진짜로 손목을 들어 볼 때만 백라이트를 켭니다(파형 판별로 오작동 방지); 기본값 켜짐"
    },
    "RaiseSensitivity": {
      "label": "라이트 민감도",
      "options": [
        "보수적",
        "보통",
        "적극적"
      ],
      "description": "적극적일수록 반응이 빠르지만 오점등도 늘어납니다"
    },
    "SleepPause": {
      "label": "깊은 수면 시 일시중지",
      "description": "Pebble Health가 깊은 수면으로 판단하는 동안 감지를 중지합니다. 배터리 절약 및 뒤척임 오작동 방지; 기본값 켜짐"
    },
    "WeatherSource": {
      "label": "날씨 소스",
      "description": "「자동」은 Pebble 날씨 플러그인을 우선 사용하고 불가 시 Open-Meteo로 자동 전환합니다. 기압과 3시간 추세는 항상 Open-Meteo를 사용합니다",
      "options": [
        "자동 (플러그인 우선)",
        "Open-Meteo만 사용"
      ]
    },
    "DataRefresh": {
      "label": "데이터 갱신 주기",
      "description": "날씨, 기압, 낚시 활성도 데이터의 재계산 및 수신 주기",
      "options": [
        "15분마다",
        "30분마다 (기본값)",
        "60분마다"
      ]
    },
    "DiagUpload": {
      "label": "테스트 모드",
      "description": "켜면 통계 초기화 및 새 세션 시작, 진단 이벤트 실시간 전송"
    },
    "DiagClear": {
      "label": "통계 지우기",
      "description": "켜고 저장하면 초기화됩니다. 토글은 자동으로 꺼집니다"
    },
    "diag": {
      "loading": "시계에서 읽는 중…",
      "today": "오늘 점등: 경로 A {a}회 · 경로 B {b}회",
      "sleep": "최근 수면 중 점등: {n}회",
      "pause": "깊은 수면 일시중지: {s} → {e}",
      "pauseLive": "진행 중",
      "pauseNone": "깊은 수면 일시중지: 기록 없음",
      "last8": "최근 8회 트리거(최신순):",
      "none": "(기록 없음)",
      "updated": "데이터 업데이트 {t}",
      "lastTrig": "최근 점등 벡터: {v}",
      "lastVeto": "최근 거부: {v}",
      "vetoDead": "완전 정지",
      "vetoTimeout": "시간 초과",
      "vetoLowRms": "미세 떨림 부족",
      "vetoTransit": "통과"
    }
  },
  "de": {
    "heading": "Solunar Cove Einstellungen",
    "submit": "Speichern",
    "raiseSensInfo0": "Konservativ: ideal im Stehen und Sitzen; leuchtet im Liegen nicht, kaum Fehlauslösungen.",
    "raiseSensInfo1": "Normal: funktioniert im Stehen, Sitzen und Liegen — ausgewogen zwischen Reaktion und Fehlauslösungen.",
    "raiseSensInfo2": "Aggressiv: leuchtet bei kleinster Handhebung; Armbewegungen können es ebenfalls auslösen.",
    "sections": {
      "SecDisplay": "Anzeige",
      "SecAnim": "Animation",
      "SecRaiseLight": "Handgelenk-Licht",
      "SecData": "Daten",
      "SecDiag": "Diagnose"
    },
    "Lang": {
      "label": "Sprache / Language",
      "description": "Ändert die Sprache dieses Menüs sowie der Detailseite und Statuszeile auf der Uhr"
    },
    "Invert": {
      "label": "Farben invertieren",
      "description": "Wirkt nur auf die untere Leiste und den Textbereich der Detailseite; die Pixelszene bleibt farbig"
    },
    "PressureShow": {
      "label": "Luftdruck anzeigen",
      "description": "Zeigt Luftdruck und 3-Std.-Trend auf der Detailseite (bei Abruffehler automatisch ausgeblendet)"
    },
    "AnimMode": {
      "label": "Animation",
      "description": "Spielt nur beim Draufschauen oder bei Interaktion und friert beim Senken energiesparend ein; Datenaktualisierungen laufen weiter",
      "options": [
        "Beim Hinschauen (Standard)",
        "Aus"
      ]
    },
    "AnimDuration": {
      "label": "Animationsdauer",
      "description": "Maximale Laufzeit pro Blick oder Interaktion vor dem Einfrieren; erneutes Anheben startet wieder",
      "options": [
        "5 Sekunden",
        "8 Sekunden (Standard)",
        "15 Sekunden",
        "Bis zum Wegschauen"
      ]
    },
    "SmartRaiseLight": {
      "label": "Smart Raise Light",
      "description": "Aktiviert die Hintergrundbeleuchtung nur bei echter Handgelenkhebung (wellenformgeprüft); standardmäßig an"
    },
    "RaiseSensitivity": {
      "label": "Licht-Empfindlichkeit",
      "options": [
        "Konservativ",
        "Normal",
        "Aggressiv"
      ],
      "description": "Aggressiver = reaktionsschneller, aber mehr Fehlauslösungen"
    },
    "SleepPause": {
      "label": "Pause im Tiefschlaf",
      "description": "Stoppt die Erkennung, solange Pebble Health Tiefschlaf meldet — spart Akku und verhindert Fehlauslösungen durch Umdrehen; standardmäßig an"
    },
    "WeatherSource": {
      "label": "Wetterquelle",
      "description": "Automatisch nutzt zuerst Pebble-Wetter-Plugins und fällt sonst auf Open-Meteo zurück; Luftdruck & 3-Std.-Trend kommen immer von Open-Meteo",
      "options": [
        "Automatisch (Plugin zuerst)",
        "Nur Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "Datenaktualisierung",
      "description": "Intervall für Wetter-, Luftdruck- und Solunar-Daten",
      "options": [
        "Alle 15 Min.",
        "Alle 30 Min. (Standard)",
        "Alle 60 Min."
      ]
    },
    "DiagUpload": {
      "label": "Testmodus",
      "description": "Setzt Zähler zurück, startet neue Sitzung und lädt Ereignisse hoch"
    },
    "DiagClear": {
      "label": "Statistik löschen",
      "description": "Einschalten und speichern zum Zurücksetzen; der Schalter stellt sich zurück"
    },
    "diag": {
      "loading": "Von der Uhr lesen…",
      "today": "Lichter heute: Pfad A {a} · Pfad B {b}",
      "sleep": "Lichter im letzten Schlaf: {n}",
      "pause": "Tiefschlaf-Pause: {s} → {e}",
      "pauseLive": "läuft",
      "pauseNone": "Tiefschlaf-Pause: noch kein Eintrag",
      "last8": "Letzte 8 Auslösungen (neueste zuerst):",
      "none": "(noch keine)",
      "updated": "Datenstand {t}",
      "lastTrig": "Letzter Auslöser: {v}",
      "lastVeto": "Letztes Veto: {v}",
      "vetoDead": "Stillstand",
      "vetoTimeout": "Zeitlimit",
      "vetoLowRms": "Wenig Zittern",
      "vetoTransit": "Durchgang"
    }
  },
  "fr": {
    "heading": "Paramètres Solunar Cove",
    "submit": "Enregistrer",
    "raiseSensInfo0": "Prudente : idéale debout et assis ; ne s'allume pas allongé, quasi aucun déclenchement intempestif.",
    "raiseSensInfo1": "Normale : fonctionne debout, assis et allongé — équilibre entre réactivité et faux déclenchements.",
    "raiseSensInfo2": "Agressive : s'allume au moindre lever de poignet ; les mouvements de bras peuvent aussi la déclencher.",
    "sections": {
      "SecDisplay": "Affichage",
      "SecAnim": "Animation",
      "SecRaiseLight": "Éclairage au poignet",
      "SecData": "Données",
      "SecDiag": "Diagnostic"
    },
    "Lang": {
      "label": "Langue / Language",
      "description": "Change la langue de ce menu ainsi que de la page de détails et du statut sur la montre"
    },
    "Invert": {
      "label": "Inverser les couleurs",
      "description": "S'applique uniquement à la barre inférieure et au texte des détails ; la scène pixel reste en couleur"
    },
    "PressureShow": {
      "label": "Afficher la pression",
      "description": "Affiche la pression atmosphérique et la tendance sur 3 h dans les détails (masquée en cas d'échec)"
    },
    "AnimMode": {
      "label": "Animation",
      "description": "Joue l'animation uniquement quand vous regardez la montre et se fige au repos pour économiser la batterie ; les données continuent de se mettre à jour",
      "options": [
        "En regardant (Défaut)",
        "Désactivée"
      ]
    },
    "AnimDuration": {
      "label": "Durée d'animation",
      "description": "Durée maximale par consultation avant mise en pause ; relevez le poignet pour relancer",
      "options": [
        "5 secondes",
        "8 secondes (Défaut)",
        "15 secondes",
        "Jusqu'au détournement"
      ]
    },
    "SmartRaiseLight": {
      "label": "Éclairage intelligent au poignet",
      "description": "N'allume le rétroéclairage que lors d'un vrai geste de consultation (vérifié par forme d'onde) ; activé par défaut"
    },
    "RaiseSensitivity": {
      "label": "Sensibilité d'éclairage",
      "options": [
        "Prudente",
        "Normale",
        "Agressive"
      ],
      "description": "Plus agressif = plus réactif, mais plus d'allumages intempestifs"
    },
    "SleepPause": {
      "label": "Pause en sommeil profond",
      "description": "Suspend la détection pendant le sommeil profond signalé par Pebble Health — économise la batterie et évite les allumages dus aux mouvements nocturnes ; activé par défaut"
    },
    "WeatherSource": {
      "label": "Source météo",
      "description": "Auto utilise d'abord les plugins météo Pebble et bascule sur Open-Meteo si indisponible ; la pression et la tendance 3 h viennent toujours d'Open-Meteo",
      "options": [
        "Auto (Plugin d'abord)",
        "Open-Meteo uniquement"
      ]
    },
    "DataRefresh": {
      "label": "Actualisation des données",
      "description": "Fréquence de mise à jour de la météo, pression et périodes solunaires",
      "options": [
        "Toutes les 15 min",
        "Toutes les 30 min (Défaut)",
        "Toutes les 60 min"
      ]
    },
    "DiagUpload": {
      "label": "Mode test",
      "description": "Réinitialise, ouvre une session et envoie les événements en direct"
    },
    "DiagClear": {
      "label": "Effacer les statistiques",
      "description": "Activez puis enregistrez pour remettre à zéro ; l'interrupteur se réinitialise"
    },
    "diag": {
      "loading": "Lecture depuis la montre…",
      "today": "Éclairages aujourd'hui : voie A {a} · voie B {b}",
      "sleep": "Éclairages pendant le dernier sommeil : {n}",
      "pause": "Pause sommeil profond : {s} → {e}",
      "pauseLive": "en cours",
      "pauseNone": "Pause sommeil profond : aucun enregistrement",
      "last8": "8 dernières activations (plus récentes) :",
      "none": "(aucune)",
      "updated": "Données mises à jour à {t}",
      "lastTrig": "Dernier déclenchement : {v}",
      "lastVeto": "Dernier veto : {v}",
      "vetoDead": "Immobile",
      "vetoTimeout": "Délai dépassé",
      "vetoLowRms": "Tremblement faible",
      "vetoTransit": "Passage"
    }
  },
  "es": {
    "heading": "Ajustes de Solunar Cove",
    "submit": "Guardar",
    "raiseSensInfo0": "Conservador: ideal de pie y sentado; no se enciende tumbado y casi nunca por error.",
    "raiseSensInfo1": "Normal: funciona de pie, sentado y tumbado — equilibrio entre respuesta y falsos encendidos.",
    "raiseSensInfo2": "Agresivo: se enciende con el menor gesto; movimientos como caminar también pueden activarlo.",
    "sections": {
      "SecDisplay": "Pantalla",
      "SecAnim": "Animación",
      "SecRaiseLight": "Luz al girar",
      "SecData": "Datos",
      "SecDiag": "Diagnóstico"
    },
    "Lang": {
      "label": "Idioma / Language",
      "description": "Cambia el idioma de este menú y de la página de detalles y estado en el reloj"
    },
    "Invert": {
      "label": "Invertir colores",
      "description": "Solo afecta a la barra inferior y al texto de detalles; la escena pixel mantiene el color"
    },
    "PressureShow": {
      "label": "Mostrar presión",
      "description": "Muestra la presión barométrica y tendencia de 3 h en detalles (se oculta si falla)"
    },
    "AnimMode": {
      "label": "Animación",
      "description": "Reproduce la animación solo mientras miras el reloj y se detiene al bajar la muñeca para ahorrar batería; los datos siguen actualizándose",
      "options": [
        "Al mirar (Por defecto)",
        "Desactivada"
      ]
    },
    "AnimDuration": {
      "label": "Duración de animación",
      "description": "Tiempo máximo por consulta antes de detenerse; vuelve a levantar la muñeca para reproducir",
      "options": [
        "5 segundos",
        "8 segundos (Por defecto)",
        "15 segundos",
        "Hasta apartar la vista"
      ]
    },
    "SmartRaiseLight": {
      "label": "Luz inteligente al girar la muñeca",
      "description": "Enciende la luz solo al levantar la muñeca de verdad (verificado por forma de onda); activado por defecto"
    },
    "RaiseSensitivity": {
      "label": "Sensibilidad de la luz",
      "options": [
        "Conservador",
        "Normal",
        "Agresivo"
      ],
      "description": "Más agresivo = más rápido, pero más encendidos falsos"
    },
    "SleepPause": {
      "label": "Pausa en sueño profundo",
      "description": "Detiene la detección mientras Pebble Health indica sueño profundo: ahorra batería y evita encendidos por vueltas en la cama; activado por defecto"
    },
    "WeatherSource": {
      "label": "Fuente del tiempo",
      "description": "Auto prioriza los plugins de tiempo de Pebble y usa Open-Meteo como respaldo; presión y tendencia 3 h usan siempre Open-Meteo",
      "options": [
        "Auto (Plugin primero)",
        "Solo Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "Actualización de datos",
      "description": "Cada cuánto se actualizan el tiempo, la presión y los datos solunares",
      "options": [
        "Cada 15 min",
        "Cada 30 min (Por defecto)",
        "Cada 60 min"
      ]
    },
    "DiagUpload": {
      "label": "Modo prueba",
      "description": "Reinicia, abre nueva sesión y sube eventos de diagnóstico en vivo"
    },
    "DiagClear": {
      "label": "Borrar estadísticas",
      "description": "Actívalo y guarda para reiniciar; el interruptor se restablece solo"
    },
    "diag": {
      "loading": "Leyendo del reloj…",
      "today": "Luces hoy: vía A {a} · vía B {b}",
      "sleep": "Luces durante el último sueño: {n}",
      "pause": "Pausa por sueño profundo: {s} → {e}",
      "pauseLive": "en curso",
      "pauseNone": "Pausa por sueño profundo: sin registros",
      "last8": "Últimas 8 activaciones (más recientes):",
      "none": "(ninguna)",
      "updated": "Datos actualizados a las {t}",
      "lastTrig": "Último disparo: {v}",
      "lastVeto": "Último veto: {v}",
      "vetoDead": "Quieto",
      "vetoTimeout": "Tiempo agotado",
      "vetoLowRms": "Temblor bajo",
      "vetoTransit": "Tránsito"
    }
  },
  "it": {
    "heading": "Impostazioni Solunar Cove",
    "submit": "Salva",
    "raiseSensInfo0": "Prudente: ideale in piedi e da seduti; non si accende da sdraiati, quasi mai per errore.",
    "raiseSensInfo1": "Normale: funziona in piedi, seduti e sdraiati — equilibrio tra reattività e accensioni involontarie.",
    "raiseSensInfo2": "Aggressiva: si accende al minimo sollevamento; i movimenti del braccio possono attivarla.",
    "sections": {
      "SecDisplay": "Display",
      "SecAnim": "Animazione",
      "SecRaiseLight": "Luce al polso",
      "SecData": "Dati",
      "SecDiag": "Diagnostica"
    },
    "Lang": {
      "label": "Lingua / Language",
      "description": "Cambia la lingua di questo menu e della pagina dettagli e barra di stato sull'orologio"
    },
    "Invert": {
      "label": "Inverti colori",
      "description": "Agisce solo sulla barra inferiore e sul testo dei dettagli; la scena pixel resta a colori"
    },
    "PressureShow": {
      "label": "Mostra pressione",
      "description": "Mostra pressione barometrica e andamento 3 h nei dettagli (nascosta se non disponibile)"
    },
    "AnimMode": {
      "label": "Animazione",
      "description": "Riproduce l'animazione solo mentre guardi l'orologio e si ferma quando abbassi il polso per risparmiare batteria; i dati continuano ad aggiornarsi",
      "options": [
        "Mentre guardi (Predefinito)",
        "Spenta"
      ]
    },
    "AnimDuration": {
      "label": "Durata animazione",
      "description": "Durata massima per ogni sguardo prima di fermarsi; alza di nuovo il polso per riprendere",
      "options": [
        "5 secondi",
        "8 secondi (Predefinito)",
        "15 secondi",
        "Finché guardi"
      ]
    },
    "SmartRaiseLight": {
      "label": "Luce intelligente al polso",
      "description": "Accende la retroilluminazione solo quando alzi davvero il polso per guardare (verifica a forma d'onda); attivata di default"
    },
    "RaiseSensitivity": {
      "label": "Sensibilità della luce",
      "options": [
        "Prudente",
        "Normale",
        "Aggressiva"
      ],
      "description": "Più aggressiva = più reattiva, ma più accensioni involontarie"
    },
    "SleepPause": {
      "label": "Pausa nel sonno profondo",
      "description": "Sospende il rilevamento mentre Pebble Health segnala sonno profondo — risparmia batteria ed evita accensioni involontarie nel sonno; attivata di default"
    },
    "WeatherSource": {
      "label": "Fonte meteo",
      "description": "Auto usa prima i plugin meteo Pebble e passa a Open-Meteo se non disponibili; pressione e trend 3 h usano sempre Open-Meteo",
      "options": [
        "Auto (Plugin prima)",
        "Solo Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "Aggiornamento dati",
      "description": "Frequenza di aggiornamento di meteo, pressione e dati solunari",
      "options": [
        "Ogni 15 min",
        "Ogni 30 min (Predefinito)",
        "Ogni 60 min"
      ]
    },
    "DiagUpload": {
      "label": "Modalità test",
      "description": "Azzera, apre una nuova sessione e invia eventi diagnostici in tempo reale"
    },
    "DiagClear": {
      "label": "Cancella statistiche",
      "description": "Attiva e salva per azzerare; l'interruttore si reimposta da solo"
    },
    "diag": {
      "loading": "Lettura dall'orologio…",
      "today": "Accensioni oggi: percorso A {a} · percorso B {b}",
      "sleep": "Accensioni durante l'ultimo sonno: {n}",
      "pause": "Pausa sonno profondo: {s} → {e}",
      "pauseLive": "in corso",
      "pauseNone": "Pausa sonno profondo: nessuna registrazione",
      "last8": "Ultime 8 attivazioni (dalla più recente):",
      "none": "(nessuna)",
      "updated": "Dati aggiornati alle {t}",
      "lastTrig": "Ultimo avvio: {v}",
      "lastVeto": "Ultimo veto: {v}",
      "vetoDead": "Fermo",
      "vetoTimeout": "Timeout",
      "vetoLowRms": "Tremore basso",
      "vetoTransit": "Transito"
    }
  },
  "pt": {
    "heading": "Definições Solunar Cove",
    "submit": "Salvar",
    "raiseSensInfo0": "Conservador: ideal em pé e sentado; não acende deitado, quase nunca por engano.",
    "raiseSensInfo1": "Normal: funciona em pé, sentado e deitado — equilíbrio entre resposta e ativações falsas.",
    "raiseSensInfo2": "Agressivo: acende ao menor levantar do pulso; balançar o braço também pode ativá-lo.",
    "sections": {
      "SecDisplay": "Ecrã",
      "SecAnim": "Animação",
      "SecRaiseLight": "Luz ao levantar",
      "SecData": "Dados",
      "SecDiag": "Diagnóstico"
    },
    "Lang": {
      "label": "Idioma / Language",
      "description": "Altera o idioma deste menu e da página de detalhes e estado no relógio"
    },
    "Invert": {
      "label": "Inverter cores",
      "description": "Afeta apenas a barra inferior e o texto dos detalhes; a cena pixel mantém as cores"
    },
    "PressureShow": {
      "label": "Mostrar pressão",
      "description": "Mostra pressão barométrica e tendência de 3 h nos detalhes (oculta se falhar)"
    },
    "AnimMode": {
      "label": "Animação",
      "description": "Reproduz apenas enquanto olhas para o relógio e pausa ao baixar o pulso para poupar bateria; os dados continuam a atualizar",
      "options": [
        "Ao olhar (Padrão)",
        "Desligada"
      ]
    },
    "AnimDuration": {
      "label": "Duração da animação",
      "description": "Duração máxima por visualização antes de parar; levanta novamente o pulso para repetir",
      "options": [
        "5 segundos",
        "8 segundos (Padrão)",
        "15 segundos",
        "Até desviar o olhar"
      ]
    },
    "SmartRaiseLight": {
      "label": "Luz inteligente ao levantar o pulso",
      "description": "Acende a luz de fundo apenas num verdadeiro gesto de olhar (verificado por forma de onda); ativado por defeito"
    },
    "RaiseSensitivity": {
      "label": "Sensibilidade da luz",
      "options": [
        "Conservador",
        "Normal",
        "Agressivo"
      ],
      "description": "Mais agressivo = mais reativo, mas mais ativações falsas"
    },
    "SleepPause": {
      "label": "Pausa em sono profundo",
      "description": "Suspende a deteção enquanto o Pebble Health indica sono profundo — poupa bateria e evita ativações ao virar-se na cama; ativado por defeito"
    },
    "WeatherSource": {
      "label": "Fonte meteorológica",
      "description": "Auto usa primeiro os plugins de tempo do Pebble e recorre ao Open-Meteo se indisponível; pressão e tendência 3 h usam sempre Open-Meteo",
      "options": [
        "Auto (Plugin primeiro)",
        "Apenas Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "Atualização de dados",
      "description": "Frequência de atualização do tempo, pressão e dados solunares",
      "options": [
        "A cada 15 min",
        "A cada 30 min (Padrão)",
        "A cada 60 min"
      ]
    },
    "DiagUpload": {
      "label": "Modo teste",
      "description": "Zera, inicia nova sessão e envia eventos de diagnóstico ao vivo"
    },
    "DiagClear": {
      "label": "Limpar estatísticas",
      "description": "Ative e guarde para repor; o interruptor repõe-se automaticamente"
    },
    "diag": {
      "loading": "A ler do relógio…",
      "today": "Luzes hoje: via A {a} · via B {b}",
      "sleep": "Luzes durante o último sono: {n}",
      "pause": "Pausa em sono profundo: {s} → {e}",
      "pauseLive": "em curso",
      "pauseNone": "Pausa em sono profundo: sem registos",
      "last8": "Últimas 8 ativações (mais recentes):",
      "none": "(nenhuma)",
      "updated": "Dados atualizados às {t}",
      "lastTrig": "Último disparo: {v}",
      "lastVeto": "Último veto: {v}",
      "vetoDead": "Imóvel",
      "vetoTimeout": "Tempo esgotado",
      "vetoLowRms": "Tremor baixo",
      "vetoTransit": "Trânsito"
    }
  },
  "nl": {
    "heading": "Solunar Cove Instellingen",
    "submit": "Opslaan",
    "raiseSensInfo0": "Conservatief: ideaal staand en zittend; licht niet op liggend, vrijwel nooit vals.",
    "raiseSensInfo1": "Normaal: werkt staand, zittend en liggend — balans tussen reactie en valse activering.",
    "raiseSensInfo2": "Aggressief: licht op bij de kleinste polsbeweging; armzwaaien kan het ook activeren.",
    "sections": {
      "SecDisplay": "Weergave",
      "SecAnim": "Animatie",
      "SecRaiseLight": "Polslicht",
      "SecData": "Gegevens",
      "SecDiag": "Diagnostiek"
    },
    "Lang": {
      "label": "Taal / Language",
      "description": "Wijzigt de taal van dit menu én van de detailpagina en statusbalk op het horloge"
    },
    "Invert": {
      "label": "Kleuren omkeren",
      "description": "Geldt alleen voor de onderste balk en tekst op de detailpagina; de pixelscène blijft in kleur"
    },
    "PressureShow": {
      "label": "Luchtdruk tonen",
      "description": "Toont luchtdruk en 3-uurstrend op de detailpagina (automatisch verborgen bij fout)"
    },
    "AnimMode": {
      "label": "Animatie",
      "description": "Speelt alleen terwijl je kijkt en bevriest zodra je de pols laat zakken om batterij te sparen; gegevens blijven bijwerken",
      "options": [
        "Tijdens kijken (Standaard)",
        "Uit"
      ]
    },
    "AnimDuration": {
      "label": "Animatieduur",
      "description": "Maximale duur per keer kijken voordat het beeld bevriest; til je pols opnieuw op om verder te spelen",
      "options": [
        "5 seconden",
        "8 seconden (Standaard)",
        "15 seconden",
        "Tot je wegkijkt"
      ]
    },
    "SmartRaiseLight": {
      "label": "Slimme polslicht",
      "description": "Schakelt de achtergrondverlichting alleen in bij een echte polsbeweging om te kijken (golfvorm-geverifieerd); standaard aan"
    },
    "RaiseSensitivity": {
      "label": "Lichtgevoeligheid",
      "options": [
        "Conservatief",
        "Normaal",
        "Aggressief"
      ],
      "description": "Aggressiever = sneller, maar meer valse activeringen"
    },
    "SleepPause": {
      "label": "Pauze bij diepe slaap",
      "description": "Stopt de detectie zolang Pebble Health diepe slaap meldt — bespaart batterij en voorkomt vals licht bij omdraaien; standaard aan"
    },
    "WeatherSource": {
      "label": "Weerbron",
      "description": "Auto gebruikt eerst Pebble-weerplugins en valt terug op Open-Meteo indien niet beschikbaar; luchtdruk & 3-uurstrend gebruiken altijd Open-Meteo",
      "options": [
        "Auto (Plugin eerst)",
        "Alleen Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "Gegevens verversen",
      "description": "Hoe vaak weer-, luchtdruk- en solunargegevens worden bijgewerkt",
      "options": [
        "Elke 15 min",
        "Elke 30 min (Standaard)",
        "Elke 60 min"
      ]
    },
    "DiagUpload": {
      "label": "Testmodus",
      "description": "Reset tellers, start nieuwe sessie en uploadt diagnose-events live"
    },
    "DiagClear": {
      "label": "Statistieken wissen",
      "description": "Zet aan en sla op om te wissen; de schakelaar reset zichzelf"
    },
    "diag": {
      "loading": "Van horloge lezen…",
      "today": "Lichten vandaag: pad A {a} · pad B {b}",
      "sleep": "Lichten tijdens laatste slaap: {n}",
      "pause": "Diepe-slaap-pauze: {s} → {e}",
      "pauseLive": "lopend",
      "pauseNone": "Diepe-slaap-pauze: nog geen registratie",
      "last8": "Laatste 8 activeringen (nieuwste eerst):",
      "none": "(nog geen)",
      "updated": "Gegevens bijgewerkt om {t}",
      "lastTrig": "Laatste trigger: {v}",
      "lastVeto": "Laatste veto: {v}",
      "vetoDead": "Stilstand",
      "vetoTimeout": "Time-out",
      "vetoLowRms": "Weinig trilling",
      "vetoTransit": "Doorgang"
    }
  },
  "ru": {
    "heading": "Настройки Solunar Cove",
    "submit": "Сохранить",
    "raiseSensInfo0": "Консервативная: для положений стоя и сидя; лёжа не включается, ложных срабатываний почти нет.",
    "raiseSensInfo1": "Обычная: работает стоя, сидя и лёжа — баланс отзывчивости и ложных включений.",
    "raiseSensInfo2": "Агрессивная: включается при малейшем подъёме руки; взмахи при ходьбе тоже могут её включать.",
    "sections": {
      "SecDisplay": "Экран",
      "SecAnim": "Анимация",
      "SecRaiseLight": "Подсветка при взгляде",
      "SecData": "Данные",
      "SecDiag": "Диагностика"
    },
    "Lang": {
      "label": "Язык / Language",
      "description": "Меняет язык этого меню, а также страницы подробностей и статуса на часах"
    },
    "Invert": {
      "label": "Инверсия цветов",
      "description": "Действует только на нижнюю панель и текст подробностей; пиксельная сцена остаётся цветной"
    },
    "PressureShow": {
      "label": "Показывать давление",
      "description": "Показывает давление и тренд за 3 часа на странице подробностей (скрывается при ошибке)"
    },
    "AnimMode": {
      "label": "Анимация",
      "description": "Играет только пока вы смотрите на часы и замирает при опускании руки для экономии заряда; данные обновляются как обычно",
      "options": [
        "Пока смотрите (По умолчанию)",
        "Выкл"
      ]
    },
    "AnimDuration": {
      "label": "Длительность анимации",
      "description": "Максимальное время показа за один взгляд до остановки; поднимите руку снова для повтора",
      "options": [
        "5 секунд",
        "8 секунд (По умолчанию)",
        "15 секунд",
        "Пока не опустите руку"
      ]
    },
    "SmartRaiseLight": {
      "label": "Умная подсветка при взгляде",
      "description": "Включает подсветку только при настоящем взгляде на часы (проверка по форме сигнала); по умолчанию включено"
    },
    "RaiseSensitivity": {
      "label": "Чувствительность подсветки",
      "options": [
        "Консервативная",
        "Обычная",
        "Агрессивная"
      ],
      "description": "Агрессивнее = быстрее срабатывает, но больше ложных включений"
    },
    "SleepPause": {
      "label": "Пауза в глубоком сне",
      "description": "Приостанавливает распознавание, пока Pebble Health сообщает о глубоком сне — экономит заряд и исключает ложные включения при ворочании; по умолчанию включено"
    },
    "WeatherSource": {
      "label": "Источник погоды",
      "description": "Авто сначала использует плагины погоды Pebble, а при недоступности — Open-Meteo; давление и тренд 3 ч всегда берутся из Open-Meteo",
      "options": [
        "Авто (сначала плагин)",
        "Только Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "Обновление данных",
      "description": "Как часто обновляются погода, давление и солунарные данные",
      "options": [
        "Каждые 15 мин",
        "Каждые 30 мин (По умолчанию)",
        "Каждые 60 мин"
      ]
    },
    "DiagUpload": {
      "label": "Режим теста",
      "description": "Сброс счётчиков, новая сессия и отправка событий в реальном времени"
    },
    "DiagClear": {
      "label": "Очистить статистику",
      "description": "Включите и сохраните для сброса; переключатель вернётся сам"
    },
    "diag": {
      "loading": "Чтение с часов…",
      "today": "Срабатываний сегодня: путь A {a} · путь B {b}",
      "sleep": "Срабатываний за последний сон: {n}",
      "pause": "Пауза в глубоком сне: {s} → {e}",
      "pauseLive": "идёт",
      "pauseNone": "Пауза в глубоком сне: записей нет",
      "last8": "Последние 8 срабатываний (сначала новые):",
      "none": "(пока нет)",
      "updated": "Данные обновлены в {t}",
      "lastTrig": "Последний запуск: {v}",
      "lastVeto": "Последний отказ: {v}",
      "vetoDead": "Неподвижно",
      "vetoTimeout": "Таймаут",
      "vetoLowRms": "Слабая дрожь",
      "vetoTransit": "Проход"
    }
  },
  "fi": {
    "heading": "Solunar Cove Asetukset",
    "submit": "Tallenna",
    "raiseSensInfo0": "Rauhallinen: sopii seisomiseen ja istumiseen; ei syty makuulla, harvemmin vääriä syttymisiä.",
    "raiseSensInfo1": "Normaali: toimii seisten, istuen ja makuulla — tasapaino herkkyyden ja väärien syttymisten välillä.",
    "raiseSensInfo2": "Aggressiivinen: syttyy pienimmästäkin ranteen noston; käden heilautukset voivat myös sytyttää sen.",
    "sections": {
      "SecDisplay": "Näyttö",
      "SecAnim": "Animaatio",
      "SecRaiseLight": "Kääntövalo",
      "SecData": "Tiedot",
      "SecDiag": "Diagnostiikka"
    },
    "Lang": {
      "label": "Kieli / Language",
      "description": "Vaihtaa tämän valikon sekä kellon lisätietosivun ja tilapalkin kielen"
    },
    "Invert": {
      "label": "Käänteiset värit",
      "description": "Vaikuttaa vain alapalkkiin ja lisätietosivun tekstiin; pikselimaisema pysyy värillisenä"
    },
    "PressureShow": {
      "label": "Näytä ilmanpaine",
      "description": "Näyttää ilmanpaineen ja 3 h trendin lisätietosivulla (piilotetaan, jos haku epäonnistuu)"
    },
    "AnimMode": {
      "label": "Animaatio",
      "description": "Toistuu vain kelloa katsottaessa ja pysähtyy ranteen laskiessa akun säästämiseksi; tiedot päivittyvät normaalisti",
      "options": [
        "Katsottaessa (Oletus)",
        "Pois"
      ]
    },
    "AnimDuration": {
      "label": "Animaation kesto",
      "description": "Enimmäiskesto yhtä katselukertaa kohti ennen pysähtymistä; nosta rannetta uudelleen jatkaaksesi",
      "options": [
        "5 sekuntia",
        "8 sekuntia (Oletus)",
        "15 sekuntia",
        "Kunnes lasket ranteen"
      ]
    },
    "SmartRaiseLight": {
      "label": "Älykäs ranteen kääntövalo",
      "description": "Sytyttää taustavalon vain kun todella käännät rannetta katsomaan (aaltomuototarkistus); oletuksena päällä"
    },
    "RaiseSensitivity": {
      "label": "Valon herkkyys",
      "options": [
        "Rauhallinen",
        "Normaali",
        "Aggressiivinen"
      ],
      "description": "Aggressiivisempi = herkempi, mutta enemmän vääriä syttymisiä"
    },
    "SleepPause": {
      "label": "Tauko syvässä unessa",
      "description": "Pysäyttää tunnistuksen, kun Pebble Health ilmoittaa syvää unta — säästää akkua ja estää vääriä syttymisiä kääntyillessä; oletuksena päällä"
    },
    "WeatherSource": {
      "label": "Säälähde",
      "description": "Auto käyttää ensin Pebble-säälaajennuksia ja siirtyy muuten Open-Meteoon; ilmanpaine ja 3 h trendi tulevat aina Open-Meteosta",
      "options": [
        "Auto (Laajennus ensin)",
        "Vain Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "Tietojen päivitysväli",
      "description": "Kuinka usein sää-, paine- ja solunaaritiedot päivitetään",
      "options": [
        "15 min välein",
        "30 min välein (Oletus)",
        "60 min välein"
      ]
    },
    "DiagUpload": {
      "label": "Testitila",
      "description": "Nollaa laskurit, aloittaa istunnon ja lähettää lokit reaaliajassa"
    },
    "DiagClear": {
      "label": "Tyhjennä tilastot",
      "description": "Laita päälle ja tallenna nollataksesi; kytkin palautuu itsestään"
    },
    "diag": {
      "loading": "Luetaan kellosta…",
      "today": "Sytytykset tänään: polku A {a} · polku B {b}",
      "sleep": "Sytytykset viime unen aikana: {n}",
      "pause": "Syvän unen tauko: {s} → {e}",
      "pauseLive": "käynnissä",
      "pauseNone": "Syvän unen tauko: ei merkintöjä",
      "last8": "Viimeisimmät 8 laukaisua (uusin ensin):",
      "none": "(ei vielä)",
      "updated": "Tiedot päivitetty {t}",
      "lastTrig": "Viimeisin laukaisu: {v}",
      "lastVeto": "Viimeisin esto: {v}",
      "vetoDead": "Paikallaan",
      "vetoTimeout": "Aikakatkaisu",
      "vetoLowRms": "Heikko tärinä",
      "vetoTransit": "Ohitus"
    }
  },
  "pl": {
    "heading": "Ustawienia Solunar Cove",
    "submit": "Zapisz",
    "raiseSensInfo0": "Konserwatywna: najlepsza na stojąco i siedząco; na leżąco nie zapala się, prawie bez fałszywych włączeń.",
    "raiseSensInfo1": "Normalna: działa na stojąco, siedząco i leżąco — balans między czułością a fałszywymi włączeniami.",
    "raiseSensInfo2": "Agresywna: zapala się przy najlżejszym uniesieniu; machanie ręką też może ją włączyć.",
    "sections": {
      "SecDisplay": "Wyświetlanie",
      "SecAnim": "Animacja",
      "SecRaiseLight": "Podświetlenie",
      "SecData": "Dane",
      "SecDiag": "Diagnostyka"
    },
    "Lang": {
      "label": "Język / Language",
      "description": "Zmienia język tego menu oraz ekranu szczegółów i paska stanu na zegarku"
    },
    "Invert": {
      "label": "Odwróć kolory",
      "description": "Dotyczy tylko dolnego paska i tekstu szczegółów; pikselowa scena pozostaje kolorowa"
    },
    "PressureShow": {
      "label": "Pokaż ciśnienie",
      "description": "Pokazuje ciśnienie i trend 3 h na ekranie szczegółów (ukrywane w razie braku danych)"
    },
    "AnimMode": {
      "label": "Animacja",
      "description": "Odtwarza animację tylko podczas patrzenia i zatrzymuje po opuszczeniu ręki, by oszczędzać baterię; dane odświeżają się normalnie",
      "options": [
        "Podczas patrzenia (Domyślnie)",
        "Wyłączona"
      ]
    },
    "AnimDuration": {
      "label": "Czas animacji",
      "description": "Maksymalny czas odtwarzania przy jednym spojrzeniu przed zatrzymaniem; unieś ponownie rękę, by wznowić",
      "options": [
        "5 sekund",
        "8 sekund (Domyślnie)",
        "15 sekund",
        "Do opuszczenia ręki"
      ]
    },
    "SmartRaiseLight": {
      "label": "Inteligentne podświetlenie nadgarstka",
      "description": "Włącza podświetlenie tylko przy prawdziwym uniesieniu nadgarstka (weryfikacja przebiegu); domyślnie włączone"
    },
    "RaiseSensitivity": {
      "label": "Czułość podświetlenia",
      "options": [
        "Konserwatywna",
        "Normalna",
        "Agresywna"
      ],
      "description": "Agresywniejsza = szybsza reakcja, ale więcej przypadkowych włączeń"
    },
    "SleepPause": {
      "label": "Pauza w głębokim śnie",
      "description": "Wstrzymuje wykrywanie, gdy Pebble Health zgłasza głęboki sen — oszczędza baterię i zapobiega przypadkowym włączeniom przy obracaniu się; domyślnie włączone"
    },
    "WeatherSource": {
      "label": "Źródło pogody",
      "description": "Auto najpierw korzysta z wtyczek pogodowych Pebble, a w razie braku przełącza się na Open-Meteo; ciśnienie i trend 3 h zawsze z Open-Meteo",
      "options": [
        "Auto (Najpierw wtyczka)",
        "Tylko Open-Meteo"
      ]
    },
    "DataRefresh": {
      "label": "Odświeżanie danych",
      "description": "Jak często odświeżane są pogoda, ciśnienie i dane solunarne",
      "options": [
        "Co 15 min",
        "Co 30 min (Domyślnie)",
        "Co 60 min"
      ]
    },
    "DiagUpload": {
      "label": "Tryb testowy",
      "description": "Zeruje liczniki, zaczyna sesję i wysyła zdarzenia na żywo"
    },
    "DiagClear": {
      "label": "Wyczyść statystyki",
      "description": "Włącz i zapisz, aby wyzerować; przełącznik sam się zresetuje"
    },
    "diag": {
      "loading": "Odczyt z zegarka…",
      "today": "Włączenia dziś: ścieżka A {a} · ścieżka B {b}",
      "sleep": "Włączenia podczas ostatniego snu: {n}",
      "pause": "Pauza w głębokim śnie: {s} → {e}",
      "pauseLive": "trwa",
      "pauseNone": "Pauza w głębokim śnie: brak zapisów",
      "last8": "Ostatnie 8 aktywacji (od najnowszej):",
      "none": "(brak)",
      "updated": "Dane zaktualizowano o {t}",
      "lastTrig": "Ostatni wyzwalacz: {v}",
      "lastVeto": "Ostatnie weto: {v}",
      "vetoDead": "Bezruch",
      "vetoTimeout": "Limit czasu",
      "vetoLowRms": "Słabe drżenie",
      "vetoTransit": "Przelot"
    }
  }
};

module.exports = {
  LANG_OPTIONS: LANG_OPTIONS,
  I18N: I18N
};
