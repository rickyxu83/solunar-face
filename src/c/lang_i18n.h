#pragma once
#include <string.h>
#include <stdbool.h>

typedef enum {
  LANG_EN = 0,
  LANG_ZH,
  LANG_ZH_TW,
  LANG_JA,
  LANG_KO,
  LANG_DE,
  LANG_FR,
  LANG_ES,
  LANG_IT,
  LANG_PT,
  LANG_NL,
  LANG_RU,
  LANG_FI,
  LANG_PL,
  LANG_COUNT
} LangId;

typedef struct {
  const char *code;
  bool use_cjk_font;
  const char *wd[7];
  const char *waiting_gps;
  const char *major_left_fmt;
  const char *minor_left_fmt;
  const char *next_bite_fmt;
  const char *calm;
  const char *detail_title;
  const char *detail_wait1;
  const char *detail_wait2;
  const char *lbl_major;
  const char *lbl_minor;
  const char *rise_set_fmt;
  const char *transit_fmt;
  const char *phase[8];
  const char *age_illum_fmt;
  const char *score_fmt;
  const char *press_fmt;
  const char *trend[3]; // 0 steady, 1 up, 2 down
} WatchStrings;

static const WatchStrings WATCH_I18N[LANG_COUNT] = {
  // 0: English (rendered with native 3x5 pixel font — pixel-identical to v0.1.16)
  [LANG_EN] = {
    .code = "en",
    .use_cjk_font = false,
    .wd = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" },
    .waiting_gps = "WAITING FOR GPS",
    .major_left_fmt = "MAJOR! %dM LEFT",
    .minor_left_fmt = "MINOR %dM LEFT",
    .next_bite_fmt = "NEXT BITE %s",
    .calm = "CALM... ZZZ",
    .detail_title = "== TODAY ==",
    .detail_wait1 = "WAITING FOR",
    .detail_wait2 = "GPS DATA...",
    .lbl_major = "MAJOR",
    .lbl_minor = "MINOR",
    .rise_set_fmt = "RISE %s  SET %s",
    .transit_fmt = "TRANSIT %s / %s",
    .phase = { "NEW", "WAX.CRESC", "FIRST QTR", "WAX.GIBB", "FULL", "WAN.GIBB", "LAST QTR", "WAN.CRESC" },
    .age_illum_fmt = "AGE %d.%dd  ILLUM %d%%",
    .score_fmt = "SCORE %d/100",
    .press_fmt = "PRESS %d.%dhPa %s",
    .trend = { "STEADY", "UP", "DOWN" }
  },
  // 1: Simplified Chinese
  [LANG_ZH] = {
    .code = "zh",
    .use_cjk_font = true,
    .wd = { "周日", "周一", "周二", "周三", "周四", "周五", "周六" },
    .waiting_gps = "等待定位",
    .major_left_fmt = "暴口! 剩%d分",
    .minor_left_fmt = "小口 剩%d分",
    .next_bite_fmt = "下次鱼口 %s",
    .calm = "平静... Zzz",
    .detail_title = "今日鱼讯",
    .detail_wait1 = "正在等待",
    .detail_wait2 = "GPS 定位...",
    .lbl_major = "暴口",
    .lbl_minor = "小口",
    .rise_set_fmt = "月升 %s 月落 %s",
    .transit_fmt = "中天 %s / %s",
    .phase = { "新月", "蛾眉月", "上弦月", "盈凸月", "满月", "亏凸月", "下弦月", "残月" },
    .age_illum_fmt = "月龄 %d.%d天 照亮 %d%%",
    .score_fmt = "鱼口评分 %d/100",
    .press_fmt = "气压 %d.%dhPa %s",
    .trend = { "平稳", "上升", "下降" }
  },
  // 2: Traditional Chinese
  [LANG_ZH_TW] = {
    .code = "zh-TW",
    .use_cjk_font = true,
    .wd = { "週日", "週一", "週二", "週三", "週四", "週五", "週六" },
    .waiting_gps = "等待定位",
    .major_left_fmt = "暴口! 剩%d分",
    .minor_left_fmt = "小口 剩%d分",
    .next_bite_fmt = "下次魚口 %s",
    .calm = "平靜... Zzz",
    .detail_title = "今日魚訊",
    .detail_wait1 = "正在等待",
    .detail_wait2 = "GPS 定位...",
    .lbl_major = "暴口",
    .lbl_minor = "小口",
    .rise_set_fmt = "月升 %s 月落 %s",
    .transit_fmt = "中天 %s / %s",
    .phase = { "新月", "蛾眉月", "上弦月", "盈凸月", "滿月", "虧凸月", "下弦月", "殘月" },
    .age_illum_fmt = "月齡 %d.%d天 照亮 %d%%",
    .score_fmt = "魚口評分 %d/100",
    .press_fmt = "氣壓 %d.%dhPa %s",
    .trend = { "平穩", "上升", "下降" }
  },
  // 3: Japanese
  [LANG_JA] = {
    .code = "ja",
    .use_cjk_font = true,
    .wd = { "日", "月", "火", "水", "木", "金", "土" },
    .waiting_gps = "GPS 待機中",
    .major_left_fmt = "大口! 残%d分",
    .minor_left_fmt = "小口 残%d分",
    .next_bite_fmt = "次回 %s",
    .calm = "穏やか... Zzz",
    .detail_title = "今日の予報",
    .detail_wait1 = "位置情報を",
    .detail_wait2 = "取得中...",
    .lbl_major = "大口",
    .lbl_minor = "小口",
    .rise_set_fmt = "月出 %s 月入 %s",
    .transit_fmt = "南中 %s / %s",
    .phase = { "新月", "三日月", "上弦", "十三夜", "満月", "更待月", "下弦", "有明月" },
    .age_illum_fmt = "月齢 %d.%d日 輝面 %d%%",
    .score_fmt = "活性スコア %d/100",
    .press_fmt = "気圧 %d.%dhPa %s",
    .trend = { "安定", "上昇", "下降" }
  },
  // 4: Korean
  [LANG_KO] = {
    .code = "ko",
    .use_cjk_font = true,
    .wd = { "일", "월", "화", "수", "목", "금", "토" },
    .waiting_gps = "GPS 대기 중",
    .major_left_fmt = "피크! %d분 남음",
    .minor_left_fmt = "마이너 %d분",
    .next_bite_fmt = "다음 입질 %s",
    .calm = "잠잠... Zzz",
    .detail_title = "오늘의 조황",
    .detail_wait1 = "GPS 위치를",
    .detail_wait2 = "기다리는 중...",
    .lbl_major = "피크",
    .lbl_minor = "마이너",
    .rise_set_fmt = "월출 %s 월몰 %s",
    .transit_fmt = "남중 %s / %s",
    .phase = { "삭", "초승달", "상현달", "상현망간", "보름달", "하현망간", "하현달", "그믐달" },
    .age_illum_fmt = "월령 %d.%d일 조도 %d%%",
    .score_fmt = "활성 점수 %d/100",
    .press_fmt = "기압 %d.%dhPa %s",
    .trend = { "유지", "상승", "하강" }
  },
  // 5: German
  [LANG_DE] = {
    .code = "de",
    .use_cjk_font = false,
    .wd = { "SO", "MO", "DI", "MI", "DO", "FR", "SA" },
    .waiting_gps = "WARTE AUF GPS",
    .major_left_fmt = "MAJOR! NOCH %dM",
    .minor_left_fmt = "MINOR NOCH %dM",
    .next_bite_fmt = "NÄCHSTE %s",
    .calm = "RUHIG... Zzz",
    .detail_title = "HEUTE",
    .detail_wait1 = "WARTE AUF",
    .detail_wait2 = "GPS-DATEN...",
    .lbl_major = "Major",
    .lbl_minor = "Minor",
    .rise_set_fmt = "Auf %s  Unter %s",
    .transit_fmt = "Transit %s / %s",
    .phase = { "Neumond", "Zun. Sichel", "1. Viertel", "Zun. Mond", "Vollmond", "Abn. Mond", "3. Viertel", "Abn. Sichel" },
    .age_illum_fmt = "Alter %d.%dd  Licht %d%%",
    .score_fmt = "Wert %d/100",
    .press_fmt = "Druck %d.%dhPa %s",
    .trend = { "Stabil", "Steigt", "Fällt" }
  },
  // 6: French
  [LANG_FR] = {
    .code = "fr",
    .use_cjk_font = false,
    .wd = { "DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM" },
    .waiting_gps = "ATTENTE GPS",
    .major_left_fmt = "MAJOR! %dM REST.",
    .minor_left_fmt = "MINOR %dM REST.",
    .next_bite_fmt = "PROCH. %s",
    .calm = "CALME... Zzz",
    .detail_title = "AUJOURD'HUI",
    .detail_wait1 = "EN ATTENTE",
    .detail_wait2 = "DU GPS...",
    .lbl_major = "Major",
    .lbl_minor = "Minor",
    .rise_set_fmt = "Lev %s  Cou %s",
    .transit_fmt = "Transit %s / %s",
    .phase = { "Nouvelle", "1er Croiss.", "1er Quart.", "Gib. Croiss.", "Pleine", "Gib. Décr.", "Dern. Quart.", "Dern. Croiss." },
    .age_illum_fmt = "Âge %d.%dj  Lum %d%%",
    .score_fmt = "Score %d/100",
    .press_fmt = "Press %d.%dhPa %s",
    .trend = { "Stable", "Hausse", "Baisse" }
  },
  // 7: Spanish
  [LANG_ES] = {
    .code = "es",
    .use_cjk_font = false,
    .wd = { "DOM", "LUN", "MAR", "MIÉ", "JUE", "VIE", "SÁB" },
    .waiting_gps = "ESPERANDO GPS",
    .major_left_fmt = "¡MAJOR! %dM",
    .minor_left_fmt = "MINOR %dM",
    .next_bite_fmt = "PRÓX. %s",
    .calm = "CALMA... Zzz",
    .detail_title = "HOY",
    .detail_wait1 = "ESPERANDO",
    .detail_wait2 = "DATOS GPS...",
    .lbl_major = "Major",
    .lbl_minor = "Minor",
    .rise_set_fmt = "Sal %s  Pue %s",
    .transit_fmt = "Tráns. %s / %s",
    .phase = { "Nueva", "Creciente", "Cuarto Cr.", "Gib. Crec.", "Llena", "Gib. Meng.", "Cuarto M.", "Menguante" },
    .age_illum_fmt = "Edad %d.%dd  Luz %d%%",
    .score_fmt = "Puntos %d/100",
    .press_fmt = "Pres %d.%dhPa %s",
    .trend = { "Estab.", "Sube", "Baja" }
  },
  // 8: Italian
  [LANG_IT] = {
    .code = "it",
    .use_cjk_font = false,
    .wd = { "DOM", "LUN", "MAR", "MER", "GIO", "VEN", "SAB" },
    .waiting_gps = "ATTESA GPS",
    .major_left_fmt = "MAJOR! %dM",
    .minor_left_fmt = "MINOR %dM",
    .next_bite_fmt = "PROSS. %s",
    .calm = "CALMA... Zzz",
    .detail_title = "OGGI",
    .detail_wait1 = "IN ATTESA",
    .detail_wait2 = "DATI GPS...",
    .lbl_major = "Major",
    .lbl_minor = "Minor",
    .rise_set_fmt = "Sor %s  Tram %s",
    .transit_fmt = "Trans. %s / %s",
    .phase = { "Nuova", "Cresc.", "1° Quarto", "Gibb. Cr.", "Piena", "Gibb. Cal.", "Ult. Quarto", "Calante" },
    .age_illum_fmt = "Età %d.%dg  Luce %d%%",
    .score_fmt = "Punti %d/100",
    .press_fmt = "Press %d.%dhPa %s",
    .trend = { "Stab.", "Sale", "Scende" }
  },
  // 9: Portuguese
  [LANG_PT] = {
    .code = "pt",
    .use_cjk_font = false,
    .wd = { "DOM", "SEG", "TER", "QUA", "QUI", "SEX", "SÁB" },
    .waiting_gps = "A AGUARDAR GPS",
    .major_left_fmt = "MAJOR! %dM",
    .minor_left_fmt = "MINOR %dM",
    .next_bite_fmt = "PRÓX. %s",
    .calm = "CALMO... Zzz",
    .detail_title = "HOJE",
    .detail_wait1 = "A AGUARDAR",
    .detail_wait2 = "DADOS GPS...",
    .lbl_major = "Major",
    .lbl_minor = "Minor",
    .rise_set_fmt = "Nasc %s  Pôr %s",
    .transit_fmt = "Trâns. %s / %s",
    .phase = { "Nova", "Cresc.", "Q. Cresc.", "Gib. Cr.", "Cheia", "Gib. Ming.", "Q. Ming.", "Minguante" },
    .age_illum_fmt = "Idade %d.%dd  Luz %d%%",
    .score_fmt = "Pontos %d/100",
    .press_fmt = "Press %d.%dhPa %s",
    .trend = { "Estáv.", "Sobe", "Desce" }
  },
  // 10: Dutch
  [LANG_NL] = {
    .code = "nl",
    .use_cjk_font = false,
    .wd = { "ZO", "MA", "DI", "WO", "DO", "VR", "ZA" },
    .waiting_gps = "WACHT OP GPS",
    .major_left_fmt = "MAJOR! NOG %dM",
    .minor_left_fmt = "MINOR NOG %dM",
    .next_bite_fmt = "VOLG. %s",
    .calm = "RUSTIG... Zzz",
    .detail_title = "VANDAAG",
    .detail_wait1 = "WACHTEN OP",
    .detail_wait2 = "GPS-DATA...",
    .lbl_major = "Major",
    .lbl_minor = "Minor",
    .rise_set_fmt = "Op %s  Ond %s",
    .transit_fmt = "Transit %s / %s",
    .phase = { "Nieuw", "Wass. Sikk.", "1e Kwart.", "Wass. Maan", "Vol", "Afn. Maan", "Laat. Kw.", "Afn. Sikk." },
    .age_illum_fmt = "Oud %d.%dd  Licht %d%%",
    .score_fmt = "Score %d/100",
    .press_fmt = "Druk %d.%dhPa %s",
    .trend = { "Stabiel", "Stijgt", "Daalt" }
  },
  // 11: Russian
  [LANG_RU] = {
    .code = "ru",
    .use_cjk_font = false,
    .wd = { "ВС", "ПН", "ВТ", "СР", "ЧТ", "ПТ", "СБ" },
    .waiting_gps = "ОЖИДАНИЕ GPS",
    .major_left_fmt = "МАЖОР! %dМ",
    .minor_left_fmt = "МИНОР %dМ",
    .next_bite_fmt = "СЛЕД. %s",
    .calm = "ТИХО... Zzz",
    .detail_title = "СЕГОДНЯ",
    .detail_wait1 = "ОЖИДАНИЕ",
    .detail_wait2 = "ДАННЫХ GPS...",
    .lbl_major = "Мажор",
    .lbl_minor = "Минор",
    .rise_set_fmt = "Восх %s Зах %s",
    .transit_fmt = "Транз %s / %s",
    .phase = { "Новолуние", "Раст. серп", "1-я четв.", "Раст. луна", "Полнолуние", "Убыв. луна", "Посл. четв.", "Убыв. серп" },
    .age_illum_fmt = "Возр %d.%dд Свет %d%%",
    .score_fmt = "Клёв %d/100",
    .press_fmt = "Давл %d.%dгПа %s",
    .trend = { "Ровно", "Рост", "Спад" }
  },
  // 12: Finnish
  [LANG_FI] = {
    .code = "fi",
    .use_cjk_font = false,
    .wd = { "SU", "MA", "TI", "KE", "TO", "PE", "LA" },
    .waiting_gps = "ODOTTAA GPS",
    .major_left_fmt = "MAJOR! %dM JÄLJ.",
    .minor_left_fmt = "MINOR %dM JÄLJ.",
    .next_bite_fmt = "SEUR. %s",
    .calm = "RAUHA... Zzz",
    .detail_title = "TÄNÄÄN",
    .detail_wait1 = "ODOTTAA",
    .detail_wait2 = "GPS-TIETOA...",
    .lbl_major = "Major",
    .lbl_minor = "Minor",
    .rise_set_fmt = "Nous %s  Lask %s",
    .transit_fmt = "Kulm. %s / %s",
    .phase = { "Uusikuu", "Kasv. sirp.", "1. nelj.", "Kasv. kuu", "Täysikuu", "Vähen. kuu", "Viim. nelj.", "Vähen. sirp." },
    .age_illum_fmt = "Ikä %d.%dp  Valo %d%%",
    .score_fmt = "Pisteet %d/100",
    .press_fmt = "Paine %d.%dhPa %s",
    .trend = { "Vakaa", "Nousee", "Laskee" }
  },
  // 13: Polish
  [LANG_PL] = {
    .code = "pl",
    .use_cjk_font = false,
    .wd = { "ND", "PN", "WT", "ŚR", "CZ", "PT", "SB" },
    .waiting_gps = "CZEKAM NA GPS",
    .major_left_fmt = "MAJOR! ZOST. %dM",
    .minor_left_fmt = "MINOR ZOST. %dM",
    .next_bite_fmt = "NAST. %s",
    .calm = "CISZA... Zzz",
    .detail_title = "DZIŚ",
    .detail_wait1 = "OCZEKIWANIE",
    .detail_wait2 = "NA GPS...",
    .lbl_major = "Major",
    .lbl_minor = "Minor",
    .rise_set_fmt = "Wsch %s Zach %s",
    .transit_fmt = "Tranz %s / %s",
    .phase = { "Nów", "Przyb. sierp", "1. kwadra", "Przyb. garb", "Pełnia", "Ubyw. garb", "Ost. kwadra", "Ubyw. sierp" },
    .age_illum_fmt = "Wiek %d.%dd Blask %d%%",
    .score_fmt = "Ocena %d/100",
    .press_fmt = "Ciśn %d.%dhPa %s",
    .trend = { "Stałe", "Rośnie", "Spada" }
  }
};

static LangId parse_lang_code(const char *s) {
  if (!s || !s[0]) return LANG_EN;
  for (int i = 0; i < LANG_COUNT; i++) {
    if (strcmp(s, WATCH_I18N[i].code) == 0) return (LangId)i;
  }
  return LANG_EN;
}

static LangId normalize_lang_id(int v) {
  if (v >= 0 && v < LANG_COUNT) return (LangId)v;
  return LANG_EN;
}
