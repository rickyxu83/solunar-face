// Multilingual dictionary (14 languages) for Solunar Cove Clay settings.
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
    "sections": {
      "SecDisplay": "显示",
      "SecAnim": "动画",
      "SecRaiseLight": "抬腕亮屏",
      "SecData": "数据"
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
      "label": "智能抬腕亮屏"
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
    "RaiseMode": {
      "label": "抬腕模式",
      "options": [
        "站坐",
        "站坐+躺姿"
      ]
    },
    "ViewAngle": {
      "label": "观看角度",
      "options": [
        "标准",
        "偏低",
        "平放"
      ]
    },
    "LowerOffDelay": {
      "label": "放下熄灯",
      "options": [
        "关闭",
        "立即",
        "3 秒",
        "5 秒",
        "8 秒"
      ]
    },
    "QuietTime": {
      "label": "勿扰时段不亮"
    }
  },
  "zh-TW": {
    "heading": "Solunar Cove 設定",
    "submit": "儲存",
    "sections": {
      "SecDisplay": "顯示",
      "SecAnim": "動畫",
      "SecRaiseLight": "抬腕亮屏",
      "SecData": "資料"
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
      "label": "智慧抬腕亮屏"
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
    "RaiseMode": {
      "label": "抬腕模式",
      "options": [
        "站坐",
        "站坐+躺姿"
      ]
    },
    "ViewAngle": {
      "label": "觀看角度",
      "options": [
        "標準",
        "偏低",
        "平放"
      ]
    },
    "LowerOffDelay": {
      "label": "放下熄燈",
      "options": [
        "關閉",
        "立即",
        "3 秒",
        "5 秒",
        "8 秒"
      ]
    },
    "QuietTime": {
      "label": "勿擾時段不亮"
    }
  },
  "en": {
    "heading": "Solunar Cove Settings",
    "submit": "Save",
    "sections": {
      "SecDisplay": "Display",
      "SecAnim": "Animation",
      "SecRaiseLight": "Raise to Wake",
      "SecData": "Data"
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
      "label": "Smart Raise Light"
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
    "RaiseMode": {
      "label": "Raise Mode",
      "options": [
        "Standing & Sitting",
        "With Lying"
      ]
    },
    "ViewAngle": {
      "label": "View Angle",
      "options": [
        "Standard",
        "Lower",
        "Flat"
      ]
    },
    "LowerOffDelay": {
      "label": "Lower-off",
      "options": [
        "Off",
        "Now",
        "3 s",
        "5 s",
        "8 s"
      ]
    },
    "QuietTime": {
      "label": "Respect Quiet Time"
    }
  },
  "ja": {
    "heading": "Solunar Cove 設定",
    "submit": "保存",
    "sections": {
      "SecDisplay": "表示",
      "SecAnim": "アニメーション",
      "SecRaiseLight": "手首上げライト",
      "SecData": "データ"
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
      "label": "スマート手首上げライト"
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
    }
  },
  "ko": {
    "heading": "Solunar Cove 설정",
    "submit": "저장",
    "sections": {
      "SecDisplay": "화면",
      "SecAnim": "애니메이션",
      "SecRaiseLight": "손목 들기 라이트",
      "SecData": "데이터"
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
      "label": "스마트 손목 들기 라이트"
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
    }
  },
  "de": {
    "heading": "Solunar Cove Einstellungen",
    "submit": "Speichern",
    "sections": {
      "SecDisplay": "Anzeige",
      "SecAnim": "Animation",
      "SecRaiseLight": "Handgelenk-Licht",
      "SecData": "Daten"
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
      "label": "Smart Raise Light"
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
    }
  },
  "fr": {
    "heading": "Paramètres Solunar Cove",
    "submit": "Enregistrer",
    "sections": {
      "SecDisplay": "Affichage",
      "SecAnim": "Animation",
      "SecRaiseLight": "Éclairage au poignet",
      "SecData": "Données"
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
      "label": "Éclairage intelligent au poignet"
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
    }
  },
  "es": {
    "heading": "Ajustes de Solunar Cove",
    "submit": "Guardar",
    "sections": {
      "SecDisplay": "Pantalla",
      "SecAnim": "Animación",
      "SecRaiseLight": "Luz al girar",
      "SecData": "Datos"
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
      "label": "Luz inteligente al girar la muñeca"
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
    }
  },
  "it": {
    "heading": "Impostazioni Solunar Cove",
    "submit": "Salva",
    "sections": {
      "SecDisplay": "Display",
      "SecAnim": "Animazione",
      "SecRaiseLight": "Luce al polso",
      "SecData": "Dati"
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
      "label": "Luce intelligente al polso"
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
    }
  },
  "pt": {
    "heading": "Definições Solunar Cove",
    "submit": "Salvar",
    "sections": {
      "SecDisplay": "Ecrã",
      "SecAnim": "Animação",
      "SecRaiseLight": "Luz ao levantar",
      "SecData": "Dados"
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
      "label": "Luz inteligente ao levantar o pulso"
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
    }
  },
  "nl": {
    "heading": "Solunar Cove Instellingen",
    "submit": "Opslaan",
    "sections": {
      "SecDisplay": "Weergave",
      "SecAnim": "Animatie",
      "SecRaiseLight": "Polslicht",
      "SecData": "Gegevens"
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
      "label": "Slimme polslicht"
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
    }
  },
  "ru": {
    "heading": "Настройки Solunar Cove",
    "submit": "Сохранить",
    "sections": {
      "SecDisplay": "Экран",
      "SecAnim": "Анимация",
      "SecRaiseLight": "Подсветка при взгляде",
      "SecData": "Данные"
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
      "label": "Умная подсветка при взгляде"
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
    }
  },
  "fi": {
    "heading": "Solunar Cove Asetukset",
    "submit": "Tallenna",
    "sections": {
      "SecDisplay": "Näyttö",
      "SecAnim": "Animaatio",
      "SecRaiseLight": "Kääntövalo",
      "SecData": "Tiedot"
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
      "label": "Älykäs ranteen kääntövalo"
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
    }
  },
  "pl": {
    "heading": "Ustawienia Solunar Cove",
    "submit": "Zapisz",
    "sections": {
      "SecDisplay": "Wyświetlanie",
      "SecAnim": "Animacja",
      "SecRaiseLight": "Podświetlenie",
      "SecData": "Dane"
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
      "label": "Inteligentne podświetlenie nadgarstka"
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
    }
  }
};

module.exports = {
  LANG_OPTIONS: LANG_OPTIONS,
  I18N: I18N
};



//////////////////
// WEBPACK FOOTER
// ./src/pkjs/i18n.js
// module id = 7
// module chunks = 0