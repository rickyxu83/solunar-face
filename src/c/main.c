/**
 * Solunar — pixel-art fishing watchface for Pebble (v0.1.0 prototype).
 *
 * Main page: a pixel fishing scene driven by real data:
 *   - day phase (night/dawn/day/dusk) from real sunrise/sunset
 *   - moon shape from real moon phase (computed on-watch too, no location
 *     needed, so it renders even without phone data)
 *   - weather from Open-Meteo (clear/cloudy/rain/snow) -> clouds & rain
 *   - water level slowly rises/falls around lunar transit times
 *   - fish + fisherman react to Major/Minor/calm solunar periods
 *
 * Detail page (wrist tap): today's Major x2 / Minor x2 windows,
 * moonrise/moonset/transits, moon phase, score, pressure.
 *
 * All displayed data is really computed/fetched (see PKJS solunar.js);
 * unavailable data renders as "--" / hidden, never faked.
 */

#include <pebble.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------ data model */

typedef struct {
  int32_t data_date;      // yyyymmdd local, 0 = none
  int32_t moon_age_x100;  // 0..2953
  int32_t moon_illum;     // 0..100
  int32_t moon_phase_idx; // 0..7
  int32_t sunrise_min;    // -1 none
  int32_t sunset_min;
  int32_t maj_s[2], maj_e[2];
  int32_t min_s[2], min_e[2];
  int32_t moonrise_min, moonset_min, transit_up, transit_down;
  int32_t score;          // 0..100
  int32_t press_x10;
  int32_t press_trend;    // 0 steady, 1 up, 2 down
  int32_t press_valid;
  int32_t weather;        // 0 clear, 1 cloudy, 2 rain, 3 snow
  int32_t weather_valid;
} SolData;

#define PERSIST_INVERT   1
#define PERSIST_PRESS    2
#define PERSIST_DATA     3

static SolData s_data;
static bool s_invert = false;
static bool s_show_press = true;

static Window *s_win;
static Window *s_detail_win;
static Layer *s_scene;
static Layer *s_detail_layer;
static int s_frame = 0;

/* ---------------------------------------------------------- layout consts */

// Derived per platform from the window bounds.
static int W, H;          // screen
static int SCENE_H;       // scene area height (>=75% of H)
static int STRIP_Y;       // status strip top
static int BAND_Y;        // solunar band top (bottom edge)
static int WL_HIGH, WL_LOW;  // waterline range (min = high water)
static int SHORE_W;       // grass ledge width
static int HUD_X, HUD_Y;  // HUD time box position

static void compute_layout(GRect bounds) {
  W = bounds.size.w;
  H = bounds.size.h;
  STRIP_Y = H - 14 - 8 - 4;   // strip 14px, band 8px, 4px gap
  SCENE_H = STRIP_Y;          // scene occupies everything above the strip
  BAND_Y = H - 8;
  WL_HIGH = SCENE_H - 80;
  WL_LOW = SCENE_H - 54;
  SHORE_W = W * 35 / 100;
#if defined(PBL_RECT)
  HUD_X = 4; HUD_Y = 4;
#else
  HUD_X = W / 2 - 40; HUD_Y = 8; // round: center-top keeps the box on-canvas
#endif
}

/* ------------------------------------------------------------- helpers */

static GColor rgb(int r, int g, int b) {
  return (GColor){ .argb = (uint8_t)(0xC0 |
      ((r / 85) << 4) | ((g / 85) << 2) | (b / 85)) };
}

static void px_rect(GContext *ctx, int x, int y, int w, int h, GColor c) {
  graphics_context_set_fill_color(ctx, c);
  graphics_fill_rect(ctx, GRect(x, y, w, h), 0, GCornerNone);
}

static unsigned hash1(unsigned x) {
  x ^= x >> 13; x *= 2654435761u; x ^= x >> 15;
  return x;
}

static void fmt_time(int min, char *buf, size_t n) {
  if (min < 0) { snprintf(buf, n, "--"); return; }
  int m = ((min % 1440) + 1440) % 1440;
  snprintf(buf, n, "%02d:%02d", m / 60, m % 60);
}

static void text(GContext *ctx, int x, int y, const char *s,
                 const char *font, GColor c, GTextAlignment align, int width) {
  graphics_context_set_text_color(ctx, c);
  graphics_draw_text(ctx, s, fonts_get_system_font(font),
                     GRect(x, y - 2, width, 30),
                     GTextOverflowModeTrailingEllipsis, align, NULL);
}

/* -------------------------------------------------- moon age (watch side) */

// Same synodic formula as PKJS: 29.53059d period, new moon 2000-01-06 18:14 UTC.
#define NEW_MOON_EPOCH 947182440.0
#define SYNODIC_D 29.53059

static double moon_age_days(time_t now) {
  double d = fmod(((double)now - NEW_MOON_EPOCH) / 86400.0, SYNODIC_D);
  if (d < 0) d += SYNODIC_D;
  return d;
}

static bool data_fresh(void) {
  if (s_data.data_date == 0) return false;
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  int32_t today = (t->tm_year + 1900) * 10000 + (t->tm_mon + 1) * 100 + t->tm_mday;
  return s_data.data_date == today;
}

static int now_minutes(void) {
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  return t->tm_hour * 60 + t->tm_min;
}

/* ------------------------------------------------------- period evaluation */

typedef enum { PERIOD_NONE, PERIOD_MINOR, PERIOD_MAJOR } PeriodState;

static bool in_period(int now, int s, int e) {
  if (s < 0) return false;
  if (e >= s) return now >= s && now < e;
  return now >= s || now < e;   // wraps midnight
}

static int minutes_left(int now, int s, int e) {
  int left = e - now;
  if (e < s) left = (now >= s) ? (e + 1440 - now) : (e - now);
  if (left < 0) left += 1440;
  return left;
}

static PeriodState current_period(int *left_out) {
  int now = now_minutes();
  for (int i = 0; i < 2; i++) {
    if (in_period(now, s_data.maj_s[i], s_data.maj_e[i])) {
      *left_out = minutes_left(now, s_data.maj_s[i], s_data.maj_e[i]);
      return PERIOD_MAJOR;
    }
  }
  for (int i = 0; i < 2; i++) {
    if (in_period(now, s_data.min_s[i], s_data.min_e[i])) {
      *left_out = minutes_left(now, s_data.min_s[i], s_data.min_e[i]);
      return PERIOD_MINOR;
    }
  }
  return PERIOD_NONE;
}

// Next period start after `now`, or -1 if none left today.
static int next_period_start(void) {
  int now = now_minutes();
  int best = -1;
  int ss[4] = { s_data.maj_s[0], s_data.maj_s[1], s_data.min_s[0], s_data.min_s[1] };
  for (int i = 0; i < 4; i++) {
    int s = ss[i];
    if (s < 0) continue;
    if (s > now && (best < 0 || s < best)) best = s;
  }
  return best;
}

/* ---------------------------------------------------------------- day phase */

typedef enum { PH_NIGHT, PH_DAWN, PH_DAY, PH_DUSK } DayPhase;

static DayPhase day_phase(void) {
  int now = now_minutes();
  if (data_fresh() && s_data.sunrise_min >= 0 && s_data.sunset_min >= 0) {
    int sr = s_data.sunrise_min, ss = s_data.sunset_min;
    if (now >= sr - 30 && now < sr + 20) return PH_DAWN;
    if (now >= sr + 20 && now < ss - 20) return PH_DAY;
    if (now >= ss - 20 && now < ss + 30) return PH_DUSK;
    return PH_NIGHT;
  }
  // No location data: honest hour-based fallback.
  int h = now / 60;
  return (h >= 6 && h < 18) ? PH_DAY : PH_NIGHT;
}

/* ------------------------------------------------------------ scene pieces */

static void draw_star_shape(GContext *ctx, int cx, int cy, int r, GColor fill) {
  // 5-pointed star via GPath, flat pixel look (crisp edges, no AA).
  GPoint pts[10];
  for (int i = 0; i < 10; i++) {
    double ang = -M_PI / 2 + i * M_PI / 5;
    double rr = (i % 2 == 0) ? r : r * 0.45;
    pts[i] = GPoint(cx + (int)(rr * cos(ang)), cy + (int)(rr * sin(ang)));
  }
  GPath p = { .num_points = 10, .points = pts };
  graphics_context_set_antialiased(ctx, false);
  graphics_context_set_fill_color(ctx, fill);
  gpath_draw_filled(ctx, &p);
}

static void draw_moon(GContext *ctx, int cx, int cy, int r, double age) {
  // Pixelated moon with real illumination: per-2px-row fill, terminator is
  // an ellipse (see notes): waxing lit = [w*cosP, w], waning = [-w, -w*cosP].
  double phase = 2.0 * M_PI * age / SYNODIC_D;
  double cp = cos(phase);
  bool waxing = age < SYNODIC_D / 2;
  // Dark disc (visible against the sky) + thin outline.
  graphics_context_set_fill_color(ctx, rgb(60, 60, 80));
  graphics_fill_circle(ctx, GPoint(cx, cy), r);
  graphics_context_set_stroke_color(ctx, rgb(140, 140, 150));
  graphics_draw_circle(ctx, GPoint(cx, cy), r);
  for (int yy = -r; yy <= r; yy += 2) {
    int w = (int)sqrt((double)(r * r - yy * yy));
    if (w < 1) continue;
    int xs, xe;
    if (waxing) { xs = (int)(w * cp); xe = w; }
    else        { xs = -w; xe = (int)(-w * cp); }
    xs &= ~1; xe |= 1;  // quantize to 2px grid for the pixel look
    px_rect(ctx, cx + xs, cy + yy, xe - xs + 1, 2, rgb(255, 240, 170));
  }
}

static void draw_sun(GContext *ctx, int cx, int cy, int r, GColor c) {
  graphics_context_set_fill_color(ctx, c);
  graphics_fill_circle(ctx, GPoint(cx, cy), r);
  // Pixel rays (cardinal).
  px_rect(ctx, cx - 1, cy - r - 4, 2, 3, c);
  px_rect(ctx, cx - 1, cy + r + 1, 2, 3, c);
  px_rect(ctx, cx - r - 4, cy - 1, 3, 2, c);
  px_rect(ctx, cx + r + 1, cy - 1, 3, 2, c);
}

static void draw_cloud(GContext *ctx, int x, int y, GColor c) {
  px_rect(ctx, x + 4,  y,     10, 6, c);
  px_rect(ctx, x + 16, y + 2, 8,  6, c);
  px_rect(ctx, x,      y + 4, 26, 8, c);
}

static void draw_fish(GContext *ctx, int x, int y, int dir, GColor body, int frame) {
  // 12x6 chunky fish; tail flips every other frame.
  int tail_dy = (frame % 2 == 0) ? 0 : 1;
  if (dir > 0) {
    px_rect(ctx, x, y + 1, 9, 4, body);
    px_rect(ctx, x - 3, y + 1 + tail_dy, 3, 2, body);
    px_rect(ctx, x + 7, y + 1, 1, 1, GColorBlack);
  } else {
    px_rect(ctx, x - 9, y + 1, 9, 4, body);
    px_rect(ctx, x, y + 1 + tail_dy, 3, 2, body);
    px_rect(ctx, x - 7, y + 1, 1, 1, GColorBlack);
  }
}

static void draw_bubble(GContext *ctx, int x, int y, const char *s) {
  // Speech bubble above the fisherman.
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, GRect(x, y, 14, 14), 2, GCornersAll);
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_draw_rect(ctx, GRect(x, y, 14, 14));
  px_rect(ctx, x + 3, y + 13, 2, 2, GColorBlack);
  px_rect(ctx, x + 5, y + 15, 2, 2, GColorBlack);
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, s, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(x - 4, y - 2, 22, 16),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static void draw_fisherman(GContext *ctx, int x, int y, bool bent_rod, int wl_y) {
  // Sitting pixel fisherman (~16x20), facing right toward the water.
  GColor skin = rgb(255, 200, 150);
  GColor cap = rgb(255, 60, 60);
  GColor shirt = rgb(60, 100, 255);
  GColor pants = rgb(40, 40, 60);
  // Head + cap
  px_rect(ctx, x + 4, y, 4, 4, skin);
  px_rect(ctx, x + 3, y - 2, 6, 3, cap);
  // Torso
  px_rect(ctx, x + 2, y + 4, 8, 7, shirt);
  // Arm toward rod
  px_rect(ctx, x + 9, y + 6, 5, 2, skin);
  // Seated legs
  px_rect(ctx, x, y + 11, 10, 3, pants);
  px_rect(ctx, x + 1, y + 14, 8, 2, rgb(90, 60, 30)); // boots
  // Rod: from hand to tip, bent during Major.
  graphics_context_set_stroke_color(ctx, rgb(120, 70, 30));
  int hx = x + 14, hy = y + 7;
  if (bent_rod) {
    int mx = x + 28, my = y + 2, tx = x + 40, ty = y + 10;
    graphics_draw_line(ctx, GPoint(hx, hy), GPoint(mx, my));
    graphics_draw_line(ctx, GPoint(mx, my), GPoint(tx, ty));
    // Line from tip down into the water.
    graphics_context_set_stroke_color(ctx, rgb(220, 220, 220));
    graphics_draw_line(ctx, GPoint(tx, ty), GPoint(tx + 6, wl_y - 2));
  } else {
    int tx = x + 40, ty = y - 4;
    graphics_draw_line(ctx, GPoint(hx, hy), GPoint(tx, ty));
    graphics_context_set_stroke_color(ctx, rgb(220, 220, 220));
    graphics_draw_line(ctx, GPoint(tx, ty), GPoint(tx + 6, wl_y - 2));
  }
}

/* ------------------------------------------------------------- main scene */

static void scene_update(Layer *layer, GContext *ctx) {
  bool fresh = data_fresh();
  DayPhase ph = day_phase();
  int weather = (fresh && s_data.weather_valid) ? s_data.weather : 0; // unknown -> clear
  int left_min = 0;
  PeriodState ps = fresh ? current_period(&left_min) : PERIOD_NONE;

  // Moon age: real computation on-watch (no location needed).
  double age = fresh ? s_data.moon_age_x100 / 100.0 : moon_age_days(time(NULL));

  // ---- sky palette ----
  GColor sky_top, sky_bot;
  switch (ph) {
    case PH_NIGHT: sky_top = rgb(6, 10, 50);    sky_bot = rgb(20, 40, 110); break;
    case PH_DAWN:  sky_top = rgb(200, 120, 200); sky_bot = rgb(255, 180, 120); break;
    case PH_DAY:   sky_top = rgb(80, 180, 255);  sky_bot = rgb(150, 220, 255); break;
    case PH_DUSK:  sky_top = rgb(170, 80, 140);  sky_bot = rgb(255, 140, 80);  break;
  }
  // Two-band pixel sky (cheap "gradient").
  px_rect(ctx, 0, 0, W, WL_HIGH / 2, sky_top);
  px_rect(ctx, 0, WL_HIGH / 2, W, WL_HIGH - WL_HIGH / 2, sky_bot);

  // ---- stars (night) ----
  if (ph == PH_NIGHT) {
    for (int i = 0; i < 14; i++) {
      int x = hash1(i * 37 + 7) % W;
      int y = hash1(i * 91 + 3) % (WL_HIGH - 30);
      px_rect(ctx, x, y, 2, 2, GColorWhite);
    }
  }

  // ---- clouds & weather ----
  GColor cloud_c = (weather == 2 || weather == 3) ? rgb(150, 150, 160)
                 : (weather == 1) ? rgb(200, 200, 210) : GColorWhite;
  int cloud_shift = (s_frame % 60) / 3;
  if (weather == 0) {
    draw_cloud(ctx, (W - 60 - cloud_shift + W) % W - 20, 34, cloud_c);
  } else if (weather == 1) {
    draw_cloud(ctx, 20 - cloud_shift / 2, 22, cloud_c);
    draw_cloud(ctx, W / 2 - cloud_shift, 40, cloud_c);
    draw_cloud(ctx, W - 60, 18, cloud_c);
  } else {
    draw_cloud(ctx, 10, 18, cloud_c);
    draw_cloud(ctx, W / 2 - 20, 30, cloud_c);
    draw_cloud(ctx, W - 70, 14, cloud_c);
  }

  // ---- sun / moon ----
  if (ph == PH_DAY && weather < 2) {
    // Sun arcs across the sky between sunrise and sunset.
    double p = 0.5;
    if (fresh && s_data.sunset_min > s_data.sunrise_min) {
      int now = now_minutes();
      p = (double)(now - s_data.sunrise_min) /
          (double)(s_data.sunset_min - s_data.sunrise_min);
      if (p < 0) p = 0;
      if (p > 1) p = 1;
    }
    int sx = 20 + (int)(p * (W - 40));
    int sy = WL_HIGH - 20 - (int)((WL_HIGH - 70) * sin(M_PI * p));
    draw_sun(ctx, sx, sy, 7, rgb(255, 220, 60));
  } else if (ph == PH_NIGHT) {
    int mx = W / 2 + 10, my = 44;
    draw_moon(ctx, mx, my, 10, age);
  } else if (ph == PH_DAWN || ph == PH_DUSK) {
    GColor sc = (ph == PH_DAWN) ? rgb(255, 200, 80) : rgb(255, 150, 60);
    int sx = (ph == PH_DAWN) ? SHORE_W + 30 : W - 50;
    draw_sun(ctx, sx, WL_HIGH - 14, 6, sc);
    if (ph == PH_DUSK) draw_moon(ctx, 40, 30, 9, age); // moon already up
  }

  // ---- shore (grass ledge) ----
  GColor grass = rgb(30, 180, 60);
  GColor dirt = rgb(140, 90, 40);
  px_rect(ctx, 0, WL_HIGH - 6, SHORE_W, WL_LOW + 6 - (WL_HIGH - 6), dirt);
  px_rect(ctx, 0, WL_HIGH - 6, SHORE_W, 6, grass);
  // Grass tufts (2px pixels).
  for (int i = 0; i < SHORE_W / 8; i++) {
    px_rect(ctx, i * 8 + (i % 3), WL_HIGH - 8, 2, 3, rgb(60, 220, 80));
  }

  // ---- water level (rises around lunar transits) ----
  double wl = 0.5;
  if (fresh) {
    int t1 = s_data.transit_up, t2 = s_data.transit_down;
    int now = now_minutes();
    int best = 720;
    if (t1 >= 0 || t2 >= 0) {
      int ts[2] = { t1, t2 };
      for (int i = 0; i < 2; i++) {
        if (ts[i] < 0) continue;
        int d = abs(now - ts[i]);
        if (d > 720) d = 1440 - d;
        if (d < best) best = d;
      }
      if (best > 372) best = 372; // single-transit edge case
      wl = 0.5 + 0.5 * cos(M_PI * ((double)best / 372.0));
      if (wl < 0) wl = 0;
    }
  }
  int wl_y = WL_HIGH + (int)((WL_LOW - WL_HIGH) * (1.0 - wl));
  GColor water = (ph == PH_NIGHT) ? rgb(0, 60, 130) :
                 (ph == PH_DAY)   ? rgb(0, 180, 255) : rgb(0, 140, 200);
  px_rect(ctx, SHORE_W, wl_y, W - SHORE_W, SCENE_H - wl_y, water);
  // Darker depths band.
  px_rect(ctx, SHORE_W, SCENE_H - 14, W - SHORE_W, 14,
          (ph == PH_NIGHT) ? rgb(0, 30, 80) : rgb(0, 110, 150));

  // Surface ripple line: sparse normally, dense when raining.
  GColor ripple = (ph == PH_NIGHT) ? rgb(120, 160, 220) : rgb(200, 240, 255);
  int step = (weather == 2 || weather == 3) ? 6 : 12;
  for (int x = SHORE_W; x < W; x += step) {
    if (((x / step) + s_frame) % 2 == 0)
      px_rect(ctx, x, wl_y, 4, 1, ripple);
  }
  if (weather == 2 || weather == 3) {
    for (int x = SHORE_W + 3; x < W; x += 10)
      px_rect(ctx, x, wl_y + 4, 3, 1, ripple);
  }

  // ---- fish (solunar state visualization) ----
  int water_h = SCENE_H - wl_y;
  GColor fish_c[3] = { rgb(255, 120, 60), rgb(255, 200, 200), rgb(180, 255, 180) };
  for (int i = 0; i < 3; i++) {
    int dir = (i % 2 == 0) ? 1 : -1;
    int speed = (ps == PERIOD_NONE) ? 1 : 2;
    int range = W - SHORE_W - 24;
    int fx = SHORE_W + 10 + ((s_frame * speed + i * 37) % range);
    if (dir < 0) fx = SHORE_W + 10 + (range - ((s_frame * speed + i * 37) % range));
    int fy;
    if (ps == PERIOD_MAJOR && i == 0) {
      // Jumping fish: leap cycle over 8 frames with splash.
      int cyc = s_frame % 8;
      int jh = (int)(18.0 * sin(M_PI * cyc / 7.0));
      fy = wl_y - 6 - jh;
      draw_fish(ctx, fx, fy, dir, fish_c[i], s_frame);
      if (cyc <= 1 || cyc >= 6) { // splash
        for (int k = 0; k < 5; k++)
          px_rect(ctx, fx - 6 + k * 3, wl_y - 2 - (k % 3), 2, 2, GColorWhite);
      }
      continue;
    }
    if (ps == PERIOD_MAJOR || ps == PERIOD_MINOR) {
      fy = wl_y + 6 + i * 7;                       // near surface
      if (ps == PERIOD_MINOR && (s_frame + i) % 5 == 0) fy -= 2; // nibble flick
    } else {
      fy = wl_y + water_h - 14 - i * 6;            // bottom, calm
    }
    if (fy + 8 > SCENE_H) fy = SCENE_H - 10;
    draw_fish(ctx, fx, fy, dir, fish_c[i], s_frame);
  }

  // ---- fisherman + rod (anchor, always present) ----
  bool bent = (ps == PERIOD_MAJOR);
  draw_fisherman(ctx, 16, WL_HIGH - 16, bent, wl_y);
  if (ps == PERIOD_MAJOR) {
    draw_bubble(ctx, 34, WL_HIGH - 34, "!");
  } else if (ps == PERIOD_NONE && fresh) {
    // Occasional "Zzz" in calm periods.
    if (s_frame % 4 < 2) draw_bubble(ctx, 34, WL_HIGH - 34, "Z");
  }

  // ---- rain overlay ----
  if (weather == 2 || weather == 3) {
    for (int i = 0; i < 18; i++) {
      int x = (hash1(i * 53) + s_frame * 7) % W;
      int y = (hash1(i * 97) + s_frame * 29) % wl_y;
      if (weather == 3) px_rect(ctx, x, y, 2, 2, GColorWhite);
      else px_rect(ctx, x, y, 1, 3, GColorWhite);
    }
  }

  // ---- HUD time box (top-left, over the scene) ----
  GColor box_bg = s_invert ? GColorBlack : GColorWhite;
  GColor box_fg = s_invert ? GColorWhite : GColorBlack;
  graphics_context_set_fill_color(ctx, box_bg);
  graphics_fill_rect(ctx, GRect(HUD_X, HUD_Y, 80, 46), 3, GCornersAll);
  graphics_context_set_stroke_color(ctx, box_fg);
  graphics_draw_rect(ctx, GRect(HUD_X, HUD_Y, 80, 46));
  time_t now_t = time(NULL);
  struct tm *lt = localtime(&now_t);
  char tbuf[8];
  if (clock_is_24h_style()) snprintf(tbuf, sizeof(tbuf), "%02d:%02d", lt->tm_hour, lt->tm_min);
  else {
    int h12 = lt->tm_hour % 12; if (h12 == 0) h12 = 12;
    snprintf(tbuf, sizeof(tbuf), "%d:%02d", h12, lt->tm_min);
  }
  graphics_context_set_text_color(ctx, box_fg);
  graphics_draw_text(ctx, tbuf, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                     GRect(HUD_X, HUD_Y + 2, 80, 28), GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
  // Activity stars 0..5 (half star = half fill).
  int score = fresh ? s_data.score : -1;
  double stars = (score >= 0) ? score / 20.0 : 0;
  for (int i = 0; i < 5; i++) {
    int sx = HUD_X + 8 + i * 13;
    GColor c = (score < 0) ? rgb(150, 150, 150)
             : (stars >= i + 1) ? rgb(255, 200, 0)
             : (stars > i)     ? rgb(255, 200, 0) : rgb(150, 150, 150);
    draw_star_shape(ctx, sx, HUD_Y + 34, 5, c);
    if (score >= 0 && stars > i && stars < i + 1) {
      // half star: cover the right half with the box background
      px_rect(ctx, sx, HUD_Y + 29, 6, 10, box_bg);
      graphics_context_set_stroke_color(ctx, box_fg);
    }
  }

  // ---- date (top-right corner, small) ----
  static const char *wd[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
  char dbuf[24];
  snprintf(dbuf, sizeof(dbuf), "%s %02d.%02d", wd[lt->tm_wday],
           lt->tm_mon + 1, lt->tm_mday);
  GColor hud_fg = GColorWhite;
#if defined(PBL_RECT)
  text(ctx, W - 96, 8, dbuf, FONT_KEY_GOTHIC_14, hud_fg, GTextAlignmentRight, 92);
#else
  text(ctx, W / 2 - 46, HUD_Y + 52, dbuf, FONT_KEY_GOTHIC_14, hud_fg, GTextAlignmentCenter, 92);
#endif

  // Sunrise/sunset mini row (drawn icons + text), top-right under the date.
  if (fresh && s_data.sunrise_min >= 0 && s_data.sunset_min >= 0) {
    char sbuf[24];
    char b1[8], b2[8];
    fmt_time(s_data.sunrise_min, b1, sizeof(b1));
    fmt_time(s_data.sunset_min, b2, sizeof(b2));
    snprintf(sbuf, sizeof(sbuf), "%s  %s", b1, b2);
#if defined(PBL_RECT)
    text(ctx, W - 118, 24, sbuf, FONT_KEY_GOTHIC_14, hud_fg,
         GTextAlignmentRight, 114);
    draw_sun(ctx, W - 116, 31, 3, rgb(255, 220, 60));
    draw_moon(ctx, W - 64, 31, 3, age);
#else
    text(ctx, W / 2 - 40, HUD_Y + 68, sbuf, FONT_KEY_GOTHIC_14, hud_fg,
         GTextAlignmentCenter, 80);
    draw_sun(ctx, W / 2 - 46, HUD_Y + 75, 3, rgb(255, 220, 60));
    draw_moon(ctx, W / 2 + 44, HUD_Y + 75, 3, age);
#endif
  }

  // ---- status strip (game dialog strip) ----
  GColor strip_bg = s_invert ? GColorBlack : GColorWhite;
  GColor strip_fg = s_invert ? GColorWhite : GColorBlack;
  px_rect(ctx, 0, STRIP_Y, W, 14, strip_bg);
  graphics_context_set_stroke_color(ctx, strip_fg);
  graphics_draw_line(ctx, GPoint(0, STRIP_Y), GPoint(W, STRIP_Y));
  graphics_draw_line(ctx, GPoint(0, STRIP_Y + 13), GPoint(W, STRIP_Y + 13));
  char msg[48];
  if (!fresh) {
    snprintf(msg, sizeof(msg), "WAITING FOR GPS...");
  } else if (ps == PERIOD_MAJOR) {
    snprintf(msg, sizeof(msg), "MAJOR! %d MIN LEFT", left_min);
  } else if (ps == PERIOD_MINOR) {
    snprintf(msg, sizeof(msg), "MINOR %d MIN LEFT", left_min);
  } else {
    int nxt = next_period_start();
    if (nxt >= 0) {
      char b[8]; fmt_time(nxt, b, sizeof(b));
      snprintf(msg, sizeof(msg), "NEXT BITE %s", b);
    } else {
      snprintf(msg, sizeof(msg), "CALM... ZZZ");
    }
  }
  graphics_context_set_text_color(ctx, strip_fg);
  graphics_draw_text(ctx, msg, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(0, STRIP_Y - 2, W, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

  // ---- 24h solunar band (bottom edge, <=8px) ----
  px_rect(ctx, 0, BAND_Y, W, 8, GColorBlack);
  int now = now_minutes();
  for (int hh = 0; hh < 24; hh++) {
    int cell_x = hh * W / 24;
    int cell_w = W / 24;
    int kind = 0; // 0 none, 1 minor, 2 major
    int mid = hh * 60 + 30;
    for (int i = 0; i < 2; i++) {
      if (fresh && in_period(mid, s_data.min_s[i], s_data.min_e[i])) kind = 1;
      if (fresh && in_period(mid, s_data.maj_s[i], s_data.maj_e[i])) kind = 2;
    }
    if (kind == 2) px_rect(ctx, cell_x, BAND_Y, cell_w - 1, 8, rgb(0, 255, 0));
    else if (kind == 1) px_rect(ctx, cell_x, BAND_Y + 4, cell_w - 1, 4, rgb(255, 255, 0));
  }
  // "Now" marker: bright pixel on top of the current hour cell.
  px_rect(ctx, now / 60 * W / 24 + 1, BAND_Y, 2, 2, rgb(255, 60, 60));
}

/* ------------------------------------------------------------ detail page */

static const char *phase_name(int idx) {
  static const char *names[8] = {
    "NEW", "WAX.CRESC", "FIRST QTR", "WAX.GIBB",
    "FULL", "WAN.GIBB", "LAST QTR", "WAN.CRESC"
  };
  return names[idx & 7];
}

static void detail_update(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  bool fresh = data_fresh();
  GColor bg = s_invert ? GColorWhite : GColorBlack;
  GColor fg = s_invert ? GColorBlack : GColorWhite;
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_rect(ctx, b, 0, GCornerNone);

  int y = 2;
  text(ctx, 0, y, "== TODAY ==", FONT_KEY_GOTHIC_18_BOLD, fg, GTextAlignmentCenter, b.size.w);
  y += 26;
  char line[48], a[8], e[8];

  if (!fresh) {
    text(ctx, 0, y + 30, "WAITING FOR", FONT_KEY_GOTHIC_18_BOLD, fg, GTextAlignmentCenter, b.size.w);
    text(ctx, 0, y + 52, "GPS DATA...", FONT_KEY_GOTHIC_18_BOLD, fg, GTextAlignmentCenter, b.size.w);
    y += 84;
  } else {
    const char *lbl[4] = { "MAJOR", "MAJOR", "MINOR", "MINOR" };
    int32_t ss[4] = { s_data.maj_s[0], s_data.maj_s[1], s_data.min_s[0], s_data.min_s[1] };
    int32_t ee[4] = { s_data.maj_e[0], s_data.maj_e[1], s_data.min_e[0], s_data.min_e[1] };
    for (int i = 0; i < 4; i++) {
      if (ss[i] < 0) continue;
      fmt_time(ss[i], a, sizeof(a));
      fmt_time(ee[i], e, sizeof(e));
      snprintf(line, sizeof(line), "%s  %s-%s", lbl[i], a, e);
      GColor dot = (i < 2) ? rgb(0, 255, 0) : rgb(255, 255, 0);
      px_rect(ctx, 10, y + 4, 8, 8, dot);
      text(ctx, 24, y, line, FONT_KEY_GOTHIC_18, fg, GTextAlignmentLeft, b.size.w - 24);
      y += 20;
    }
    fmt_time(s_data.moonrise_min, a, sizeof(a));
    fmt_time(s_data.moonset_min, e, sizeof(e));
    snprintf(line, sizeof(line), "RISE %s  SET %s", a, e);
    text(ctx, 10, y, line, FONT_KEY_GOTHIC_18, fg, GTextAlignmentLeft, b.size.w - 10);
    y += 20;
    fmt_time(s_data.transit_up, a, sizeof(a));
    fmt_time(s_data.transit_down, e, sizeof(e));
    snprintf(line, sizeof(line), "TRANSIT %s / %s", a, e);
    text(ctx, 10, y, line, FONT_KEY_GOTHIC_18, fg, GTextAlignmentLeft, b.size.w - 10);
    y += 20;
  }

  // Moon phase: from data when fresh, otherwise computed on-watch.
  double age = fresh ? s_data.moon_age_x100 / 100.0 : moon_age_days(time(NULL));
  double ill = fresh ? s_data.moon_illum / 100.0 : (1 - cos(2 * M_PI * age / SYNODIC_D)) / 2;
  int pidx = (int)(age / (SYNODIC_D / 8) + 0.5) % 8;
  snprintf(line, sizeof(line), "MOON %s", phase_name(pidx));
  text(ctx, 10, y, line, FONT_KEY_GOTHIC_18, fg, GTextAlignmentLeft, b.size.w - 10);
  y += 20;
  // Pebble snprintf has no %f: split age into integer + decimal manually.
  int age_x10 = (int)(age * 10 + 0.5);
  snprintf(line, sizeof(line), "AGE %d.%dd  ILLUM %d%%", age_x10 / 10,
           age_x10 % 10, (int)(ill * 100 + 0.5));
  text(ctx, 10, y, line, FONT_KEY_GOTHIC_18, fg, GTextAlignmentLeft, b.size.w - 10);
  y += 20;
  if (fresh) {
    snprintf(line, sizeof(line), "SCORE %d/100", (int)s_data.score);
    text(ctx, 10, y, line, FONT_KEY_GOTHIC_18, fg, GTextAlignmentLeft, b.size.w - 10);
    y += 20;
    if (s_show_press && s_data.press_valid) {
      const char *tr = s_data.press_trend == 1 ? "UP" :
                       s_data.press_trend == 2 ? "DOWN" : "STEADY";
      snprintf(line, sizeof(line), "PRESS %d.%dhPa %s", (int)(s_data.press_x10 / 10),
               (int)(s_data.press_x10 % 10), tr);
      text(ctx, 10, y, line, FONT_KEY_GOTHIC_18, fg, GTextAlignmentLeft, b.size.w - 10);
      y += 20;
    }
  }
}

/* ------------------------------------------------------------ input/timers */

static void tap_toggle(AccelAxisType axis, int32_t dir) {
  (void)axis; (void)dir;
  if (window_stack_get_top_window() == s_detail_win) window_stack_pop(true);
  else window_stack_push(s_detail_win, true);
}

static void main_click_provider(void *ctx) { (void)ctx; }

static void timer_cb(void *data) {
  s_frame++;
  layer_mark_dirty(s_scene);
  app_timer_register(1000, timer_cb, NULL);
}

/* ------------------------------------------------------------ messaging */

static void inbox(DictionaryIterator *it, void *ctx) {
  bool got_data = false;
  Tuple *t;
  if ((t = dict_find(it, MESSAGE_KEY_Invert))) {
    s_invert = t->value->int32 != 0;
    persist_write_int(PERSIST_INVERT, s_invert ? 1 : 0);
  }
  if ((t = dict_find(it, MESSAGE_KEY_PressureShow))) {
    s_show_press = t->value->int32 != 0;
    persist_write_int(PERSIST_PRESS, s_show_press ? 1 : 0);
  }
#define GETI(key, field) \
  if ((t = dict_find(it, key))) { s_data.field = t->value->int32; got_data = true; }
  GETI(MESSAGE_KEY_DataDate, data_date)
  GETI(MESSAGE_KEY_MoonAgeX100, moon_age_x100)
  GETI(MESSAGE_KEY_MoonIllum, moon_illum)
  GETI(MESSAGE_KEY_MoonPhaseIdx, moon_phase_idx)
  GETI(MESSAGE_KEY_SunriseMin, sunrise_min)
  GETI(MESSAGE_KEY_SunsetMin, sunset_min)
  GETI(MESSAGE_KEY_Major1Start, maj_s[0])
  GETI(MESSAGE_KEY_Major1End, maj_e[0])
  GETI(MESSAGE_KEY_Major2Start, maj_s[1])
  GETI(MESSAGE_KEY_Major2End, maj_e[1])
  GETI(MESSAGE_KEY_Minor1Start, min_s[0])
  GETI(MESSAGE_KEY_Minor1End, min_e[0])
  GETI(MESSAGE_KEY_Minor2Start, min_s[1])
  GETI(MESSAGE_KEY_Minor2End, min_e[1])
  GETI(MESSAGE_KEY_MoonriseMin, moonrise_min)
  GETI(MESSAGE_KEY_MoonsetMin, moonset_min)
  GETI(MESSAGE_KEY_TransitUpMin, transit_up)
  GETI(MESSAGE_KEY_TransitDownMin, transit_down)
  GETI(MESSAGE_KEY_Score, score)
  GETI(MESSAGE_KEY_PressHPaX10, press_x10)
  GETI(MESSAGE_KEY_PressTrend, press_trend)
  GETI(MESSAGE_KEY_PressValid, press_valid)
  GETI(MESSAGE_KEY_WeatherCode, weather)
  GETI(MESSAGE_KEY_WeatherValid, weather_valid)
#undef GETI
  if (got_data) persist_write_data(PERSIST_DATA, &s_data, sizeof(s_data));
  layer_mark_dirty(s_scene);
  if (s_detail_layer) layer_mark_dirty(s_detail_layer);
}

static void in_drop(AppMessageResult r, void *c) { (void)r; (void)c; }

/* ------------------------------------------------------------------ init */

static void main_win_load(Window *win) {
  Layer *root = window_get_root_layer(win);
  GRect b = layer_get_bounds(root);
  compute_layout(b);
  s_scene = layer_create(b);
  layer_set_update_proc(s_scene, scene_update);
  layer_add_child(root, s_scene);
}

static void detail_win_load(Window *win) {
  Layer *root = window_get_root_layer(win);
  GRect b = layer_get_bounds(root);
  s_detail_layer = layer_create(b);
  layer_set_update_proc(s_detail_layer, detail_update);
  layer_add_child(root, s_detail_layer);
}

static void init(void) {
  memset(&s_data, 0, sizeof(s_data));
  if (persist_exists(PERSIST_DATA)) persist_read_data(PERSIST_DATA, &s_data, sizeof(s_data));
  if (persist_exists(PERSIST_INVERT)) s_invert = persist_read_int(PERSIST_INVERT) != 0;
  if (persist_exists(PERSIST_PRESS)) s_show_press = persist_read_int(PERSIST_PRESS) != 0;

  s_win = window_create();
  window_set_click_config_provider(s_win, main_click_provider);
  window_set_window_handlers(s_win, (WindowHandlers){
    .load = main_win_load,
    .unload = NULL,
  });

  s_detail_win = window_create();
  window_set_click_config_provider(s_detail_win, main_click_provider);
  window_set_window_handlers(s_detail_win, (WindowHandlers){
    .load = detail_win_load,
    .unload = NULL,
  });

  window_stack_push(s_win, true);

  app_message_register_inbox_received(inbox);
  app_message_register_inbox_dropped(in_drop);
  app_message_open(256, 128);

  // Pebble convention: watchface buttons are system-owned (launcher /
  // timeline quickview), so the detail page toggles with a wrist tap.
  accel_tap_service_subscribe(tap_toggle);

  app_timer_register(1000, timer_cb, NULL);
}

static void deinit(void) {
  accel_tap_service_unsubscribe();
  layer_destroy(s_scene);
  layer_destroy(s_detail_layer);
  window_destroy(s_win);
  window_destroy(s_detail_win);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
