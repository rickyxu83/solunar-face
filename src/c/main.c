/**
 * Solunar v0.2.0 — pixel-art fishing watchface (art overhaul).
 *
 * Data layer and five-factor scene logic are identical to v0.1.0:
 *   - day phase (night/dawn/day/dusk) from real sunrise/sunset
 *   - moon shape from real moon phase (computed on-watch, no location needed)
 *   - weather from Open-Meteo (clear/cloudy/rain/snow) -> clouds & rain
 *   - water level rises/falls around lunar transit times
 *   - fish + fisherman react to Major/Minor/calm solunar periods
 *
 * v0.2.0 restyles everything in a warm 8-bit game look (style reference:
 * outlined chunky pixel time, shaded + outlined sprites, iconized bottom
 * bar). All artwork is programmatic and original.
 *
 * Detail page (wrist tap): today's Major x2 / Minor x2 windows,
 * moonrise/moonset/transits, moon phase, score, pressure.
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

static int W, H;          // screen
static int SCENE_H;       // scene area height (>=75% of H)
static int STRIP_Y;       // status strip top
static int INFO_Y;        // bottom info bar top
static int BAND_Y;        // solunar band top (bottom edge)
static int WL_HIGH, WL_LOW;  // waterline range (min = high water)
static int SHORE_W;       // grass ledge width
static int TM_X, TM_Y;    // big pixel time position

static void compute_layout(GRect bounds) {
  W = bounds.size.w;
  H = bounds.size.h;
  STRIP_Y = H - 16 - 18 - 8 - 6; // strip 16 + info bar 18 + band 8 + gaps
  SCENE_H = STRIP_Y;
  INFO_Y = STRIP_Y + 16 + 2;
  BAND_Y = H - 8;
  WL_HIGH = SCENE_H - 80;
  WL_LOW = SCENE_H - 54;
  SHORE_W = W * 35 / 100;
#if defined(PBL_RECT)
  TM_X = 8;  TM_Y = 14;
#else
  TM_X = W / 2 - 42; TM_Y = 12;   // round: center-top stays on-canvas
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

/* -------------------------------------------------------- 3x5 pixel font */

// Chunky 3x5 glyphs; bit layout per row: 0b100 = left col, 0b001 = right col.
static const uint8_t G_0[5] = {7,5,5,5,7};
static const uint8_t G_1[5] = {2,6,2,2,7};
static const uint8_t G_2[5] = {7,1,7,4,7};
static const uint8_t G_3[5] = {7,1,7,1,7};
static const uint8_t G_4[5] = {5,5,7,1,1};
static const uint8_t G_5[5] = {7,4,7,1,7};
static const uint8_t G_6[5] = {7,4,7,5,7};
static const uint8_t G_7[5] = {7,1,2,2,2};
static const uint8_t G_8[5] = {7,5,7,5,7};
static const uint8_t G_9[5] = {7,5,7,1,7};
static const uint8_t G_A[5] = {2,5,7,5,5};
static const uint8_t G_B[5] = {6,5,6,5,6};
static const uint8_t G_C[5] = {3,4,4,4,3};
static const uint8_t G_D[5] = {6,5,5,5,6};
static const uint8_t G_E[5] = {7,4,6,4,7};
static const uint8_t G_F[5] = {7,4,6,4,4};
static const uint8_t G_G[5] = {3,4,5,5,3};
static const uint8_t G_H[5] = {5,5,7,5,5};
static const uint8_t G_I[5] = {7,2,2,2,7};
static const uint8_t G_J[5] = {1,1,1,5,2};
static const uint8_t G_K[5] = {5,5,6,5,5};
static const uint8_t G_L[5] = {4,4,4,4,7};
static const uint8_t G_M[5] = {5,7,7,5,5};
static const uint8_t G_N[5] = {6,5,5,5,5};
static const uint8_t G_O[5] = {2,5,5,5,2};
static const uint8_t G_P[5] = {6,5,6,4,4};
static const uint8_t G_Q[5] = {2,5,5,6,3};
static const uint8_t G_R[5] = {6,5,6,5,5};
static const uint8_t G_S[5] = {3,4,2,1,6};
static const uint8_t G_T[5] = {7,2,2,2,2};
static const uint8_t G_U[5] = {5,5,5,5,7};
static const uint8_t G_V[5] = {5,5,5,5,2};
static const uint8_t G_W[5] = {5,5,7,7,5};
static const uint8_t G_X[5] = {5,5,2,5,5};
static const uint8_t G_Y[5] = {5,5,2,2,2};
static const uint8_t G_Z[5] = {7,1,2,4,7};
static const uint8_t G_COLON[5] = {0,2,0,2,0};
static const uint8_t G_DOT[5]   = {0,0,0,0,2};
static const uint8_t G_DASH[5]  = {0,0,7,0,0};
static const uint8_t G_BANG[5]  = {2,2,2,0,2};
static const uint8_t G_PCT[5]   = {5,1,2,4,5};
static const uint8_t G_SLASH[5] = {1,1,2,4,4};
static const uint8_t G_SPACE[5] = {0,0,0,0,0};

static const uint8_t *glyph_for(char c) {
  switch (c) {
    case '0': return G_0; case '1': return G_1; case '2': return G_2;
    case '3': return G_3; case '4': return G_4; case '5': return G_5;
    case '6': return G_6; case '7': return G_7; case '8': return G_8;
    case '9': return G_9;
    case 'A': return G_A; case 'B': return G_B; case 'C': return G_C;
    case 'D': return G_D; case 'E': return G_E; case 'F': return G_F;
    case 'G': return G_G; case 'H': return G_H; case 'I': return G_I;
    case 'J': return G_J; case 'K': return G_K; case 'L': return G_L;
    case 'M': return G_M; case 'N': return G_N; case 'O': return G_O;
    case 'P': return G_P; case 'Q': return G_Q; case 'R': return G_R;
    case 'S': return G_S; case 'T': return G_T; case 'U': return G_U;
    case 'V': return G_V; case 'W': return G_W; case 'X': return G_X;
    case 'Y': return G_Y; case 'Z': return G_Z;
    case ':': return G_COLON; case '.': return G_DOT;
    case '-': return G_DASH; case '!': return G_BANG;
    case '%': return G_PCT;  case '/': return G_SLASH;
    default:  return G_SPACE;
  }
}

static void draw_glyph(GContext *ctx, int x, int y, const uint8_t *g,
                       int scale, GColor c) {
  graphics_context_set_fill_color(ctx, c);
  for (int r = 0; r < 5; r++) {
    for (int col = 0; col < 3; col++) {
      if (g[r] & (4 >> col))
        graphics_fill_rect(ctx, GRect(x + col * scale, y + r * scale,
                                      scale, scale), 0, GCornerNone);
    }
  }
}

// Advance per char: (3 glyph cols + 1 gap col) * scale.
static int px_advance(int scale) { return 4 * scale; }

static int px_string_width(const char *s, int scale) {
  int n = 0;
  for (const char *p = s; *p; p++) n++;
  return n * px_advance(scale) - scale;
}

/**
 * Draw a pixel string with the reference look: drop shadow, thick outline,
 * then the fill. Outline is one scaled-pixel thick in all 8 directions.
 */
static void draw_px_string(GContext *ctx, int x, int y, const char *s,
                           int scale, GColor fill, GColor ink) {
  int cx = x;
  for (const char *p = s; *p; p++, cx += px_advance(scale)) {
    const uint8_t *g = glyph_for(*p);
    // shadow (down-right)
    draw_glyph(ctx, cx + scale, y + scale, g, scale, ink);
    // outline (8 directions)
    draw_glyph(ctx, cx - scale, y, g, scale, ink);
    draw_glyph(ctx, cx + scale, y, g, scale, ink);
    draw_glyph(ctx, cx, y - scale, g, scale, ink);
    draw_glyph(ctx, cx, y + scale, g, scale, ink);
    draw_glyph(ctx, cx - scale, y - scale, g, scale, ink);
    draw_glyph(ctx, cx + scale, y - scale, g, scale, ink);
    draw_glyph(ctx, cx - scale, y + scale, g, scale, ink);
    draw_glyph(ctx, cx + scale, y + scale, g, scale, ink);
    // fill
    draw_glyph(ctx, cx, y, g, scale, fill);
  }
}

// Plain (no outline) tiny pixel text, for bottom bars and detail rows.
static void draw_px_plain(GContext *ctx, int x, int y, const char *s,
                          int scale, GColor fill) {
  int cx = x;
  for (const char *p = s; *p; p++, cx += px_advance(scale))
    draw_glyph(ctx, cx, y, glyph_for(*p), scale, fill);
}

/* -------------------------------------------------- moon age (watch side) */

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
  return now >= s || now < e;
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
  int h = now / 60;
  return (h >= 6 && h < 18) ? PH_DAY : PH_NIGHT;
}

/* ------------------------------------------------------------- palette */

// Warm-saturated ink & cream used across HUD, bars and detail page.
static GColor ink(void)  { return rgb(45, 35, 55); }
static GColor cream(void){ return rgb(255, 245, 220); }

/* ------------------------------------------------------------ scene pieces */

static void draw_star_shape(GContext *ctx, int cx, int cy, int r,
                            GColor fill, GColor outl) {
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
  graphics_context_set_stroke_color(ctx, outl);
  gpath_draw_outline(ctx, &p);
}

static void draw_moon(GContext *ctx, int cx, int cy, int r, double age) {
  double phase = 2.0 * M_PI * age / SYNODIC_D;
  double cp = cos(phase);
  bool waxing = age < SYNODIC_D / 2;
  // Halo ring, dark disc, outline, then lit rows (2px quantized).
  graphics_context_set_stroke_color(ctx, rgb(180, 170, 190));
  graphics_draw_circle(ctx, GPoint(cx, cy), r + 3);
  graphics_context_set_fill_color(ctx, rgb(70, 55, 90));
  graphics_fill_circle(ctx, GPoint(cx, cy), r);
  graphics_context_set_stroke_color(ctx, ink());
  graphics_draw_circle(ctx, GPoint(cx, cy), r);
  for (int yy = -r; yy <= r; yy += 2) {
    int w = (int)sqrt((double)(r * r - yy * yy));
    if (w < 1) continue;
    int xs, xe;
    if (waxing) { xs = (int)(w * cp); xe = w; }
    else        { xs = -w; xe = (int)(-w * cp); }
    xs &= ~1; xe |= 1;
    px_rect(ctx, cx + xs, cy + yy, xe - xs + 1, 2, rgb(255, 235, 170));
  }
}

static void draw_sun(GContext *ctx, int cx, int cy, int r, GColor c) {
  // Halo ring + warm core + chunky rays with ink outline dots.
  graphics_context_set_stroke_color(ctx, rgb(255, 240, 160));
  graphics_draw_circle(ctx, GPoint(cx, cy), r + 3);
  graphics_context_set_fill_color(ctx, c);
  graphics_fill_circle(ctx, GPoint(cx, cy), r);
  graphics_context_set_stroke_color(ctx, rgb(200, 120, 40));
  graphics_draw_circle(ctx, GPoint(cx, cy), r);
  px_rect(ctx, cx - 1, cy - r - 5, 2, 3, c);
  px_rect(ctx, cx - 1, cy + r + 2, 2, 3, c);
  px_rect(ctx, cx - r - 5, cy - 1, 3, 2, c);
  px_rect(ctx, cx + r + 2, cy - 1, 3, 2, c);
}

static void draw_cloud(GContext *ctx, int x, int y, GColor c, GColor shade) {
  // Puffy lobes with a bottom shadow band (two-tone, ink outline).
  graphics_context_set_fill_color(ctx, ink());
  graphics_fill_rect(ctx, GRect(x - 2, y + 10, 30, 3), 0, GCornerNone);
  px_rect(ctx, x + 4,  y,      10, 6, c);
  px_rect(ctx, x + 16, y + 2,  8,  6, c);
  px_rect(ctx, x,      y + 4, 26, 8, c);
  px_rect(ctx, x + 2,  y + 10, 22, 3, shade);
}

static void draw_fish(GContext *ctx, int x, int y, int dir,
                      GColor body, GColor belly, int frame) {
  // Two-tone fish with dorsal fin, tail (2-frame swing) and eye.
  int tail_dy = (frame % 2 == 0) ? 0 : 1;
  GColor outl = ink();
  if (dir > 0) {
    // tail
    px_rect(ctx, x - 4, y + 2 + tail_dy, 3, 3, outl);
    px_rect(ctx, x - 3, y + 3 + tail_dy, 2, 1, body);
    // dorsal fin
    px_rect(ctx, x + 2, y - 1, 4, 2, outl);
    // body top shade / main / belly
    px_rect(ctx, x, y + 1, 10, 2, outl);
    px_rect(ctx, x, y + 3, 10, 3, body);
    px_rect(ctx, x + 1, y + 6, 8, 1, belly);
    // eye
    px_rect(ctx, x + 7, y + 3, 1, 1, outl);
  } else {
    px_rect(ctx, x + 1, y + 2 + tail_dy, 3, 3, outl);
    px_rect(ctx, x + 1, y + 3 + tail_dy, 2, 1, body);
    px_rect(ctx, x - 6, y - 1, 4, 2, outl);
    px_rect(ctx, x - 10, y + 1, 10, 2, outl);
    px_rect(ctx, x - 10, y + 3, 10, 3, body);
    px_rect(ctx, x - 9, y + 6, 8, 1, belly);
    px_rect(ctx, x - 8, y + 3, 1, 1, outl);
  }
}

static void draw_bubble(GContext *ctx, int x, int y, const char *s) {
  graphics_context_set_fill_color(ctx, cream());
  graphics_fill_rect(ctx, GRect(x, y, 14, 14), 2, GCornersAll);
  graphics_context_set_stroke_color(ctx, ink());
  graphics_draw_rect(ctx, GRect(x, y, 14, 14));
  px_rect(ctx, x + 3, y + 13, 2, 2, ink());
  px_rect(ctx, x + 5, y + 15, 2, 2, ink());
  draw_px_plain(ctx, x + 5, y + 3, s, 1, ink());
}

static void draw_fisherman(GContext *ctx, int x, int y, bool bent_rod, int wl_y) {
  // Sitting fisherman with straw hat, outlined silhouette, curved rod.
  GColor skin = rgb(255, 200, 150);
  GColor hat  = rgb(235, 190, 90);
  GColor hatd = rgb(180, 130, 50);
  GColor shirt = rgb(70, 110, 235);
  GColor shirtd = rgb(40, 60, 160);
  GColor pants = rgb(60, 45, 70);
  GColor boots = rgb(120, 75, 35);
  // Straw hat (cone + brim with darker rim)
  px_rect(ctx, x + 4, y - 5, 4, 2, hatd);
  px_rect(ctx, x + 2, y - 3, 8, 3, hat);
  px_rect(ctx, x, y - 1, 12, 2, hatd);
  // Face
  px_rect(ctx, x + 3, y + 1, 6, 5, skin);
  px_rect(ctx, x + 7, y + 2, 1, 1, ink());       // eye
  px_rect(ctx, x + 3, y + 5, 6, 1, rgb(230, 170, 120)); // jaw shade
  // Shirt (two-tone + outline)
  px_rect(ctx, x + 1, y + 6, 9, 7, shirt);
  px_rect(ctx, x + 1, y + 6, 9, 1, shirtd);
  px_rect(ctx, x + 1, y + 12, 9, 1, shirtd);
  // Arm toward rod
  px_rect(ctx, x + 9, y + 8, 6, 2, skin);
  // Seated legs + boots
  px_rect(ctx, x, y + 13, 11, 3, pants);
  px_rect(ctx, x + 2, y + 16, 8, 2, boots);
  // Rod: curved arc (hand -> mid -> tip), bent harder during Major.
  graphics_context_set_stroke_color(ctx, rgb(120, 70, 30));
  int hx = x + 15, hy = y + 9;
  int mx, my, tx, ty;
  if (bent_rod) {
    mx = x + 28; my = y + 3; tx = x + 40; ty = y + 12;
  } else {
    mx = x + 27; my = y + 2; tx = x + 40; ty = y - 2;
  }
  graphics_draw_line(ctx, GPoint(hx, hy), GPoint(mx, my));
  graphics_draw_line(ctx, GPoint(mx, my), GPoint(tx, ty));
  // Rod tip highlight
  px_rect(ctx, tx - 1, ty - 1, 2, 2, rgb(200, 140, 70));
  // Fishing line from tip into the water
  graphics_context_set_stroke_color(ctx, rgb(230, 230, 235));
  graphics_draw_line(ctx, GPoint(tx + 1, ty + 1), GPoint(tx + 6, wl_y - 1));
}

/* ------------------------------------------------------------- main scene */

static void scene_update(Layer *layer, GContext *ctx) {
  bool fresh = data_fresh();
  DayPhase ph = day_phase();
  int weather = (fresh && s_data.weather_valid) ? s_data.weather : 0;
  int left_min = 0;
  PeriodState ps = fresh ? current_period(&left_min) : PERIOD_NONE;
  double age = fresh ? s_data.moon_age_x100 / 100.0 : moon_age_days(time(NULL));

  // ---- sky palette (warm) ----
  GColor sky_top, sky_bot;
  switch (ph) {
    case PH_NIGHT: sky_top = rgb(30, 25, 70);   sky_bot = rgb(70, 45, 100); break;
    case PH_DAWN:  sky_top = rgb(250, 140, 170); sky_bot = rgb(255, 200, 130); break;
    case PH_DAY:   sky_top = rgb(70, 180, 240);  sky_bot = rgb(160, 220, 240); break;
    case PH_DUSK:  sky_top = rgb(190, 80, 110);  sky_bot = rgb(255, 150, 70);  break;
  }
  px_rect(ctx, 0, 0, W, WL_HIGH / 2, sky_top);
  px_rect(ctx, 0, WL_HIGH / 2, W, WL_HIGH - WL_HIGH / 2, sky_bot);

  // ---- stars (two sizes, night) ----
  if (ph == PH_NIGHT) {
    for (int i = 0; i < 12; i++) {
      int x = hash1(i * 37 + 7) % W;
      int y = hash1(i * 91 + 3) % (WL_HIGH - 30);
      if (i % 3 == 0) px_rect(ctx, x, y, 2, 2, GColorWhite);
      else px_rect(ctx, x, y, 1, 1, rgb(230, 220, 240));
    }
  }

  // ---- clouds & weather ----
  GColor cloud_c = (weather >= 2) ? rgb(190, 180, 190) : cream();
  GColor cloud_s = (weather >= 2) ? rgb(130, 120, 140) : rgb(200, 195, 210);
  int cloud_shift = (s_frame % 60) / 3;
  if (weather == 0) {
    draw_cloud(ctx, (W - 60 - cloud_shift + W) % W - 20, 36, cloud_c, cloud_s);
  } else if (weather == 1) {
    draw_cloud(ctx, 20 - cloud_shift / 2, 22, cloud_c, cloud_s);
    draw_cloud(ctx, W / 2 - cloud_shift, 42, cloud_c, cloud_s);
    draw_cloud(ctx, W - 60, 18, cloud_c, cloud_s);
  } else {
    draw_cloud(ctx, 10, 18, cloud_c, cloud_s);
    draw_cloud(ctx, W / 2 - 20, 32, cloud_c, cloud_s);
    draw_cloud(ctx, W - 70, 14, cloud_c, cloud_s);
  }

  // ---- sun / moon ----
  if (ph == PH_DAY && weather < 2) {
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
    draw_sun(ctx, sx, sy, 7, rgb(255, 215, 60));
  } else if (ph == PH_NIGHT) {
#if defined(PBL_RECT)
    draw_moon(ctx, W - 48, 44, 10, age);
#else
    draw_moon(ctx, W - 72, 44, 10, age);
#endif
  } else if (ph == PH_DAWN || ph == PH_DUSK) {
    GColor sc = (ph == PH_DAWN) ? rgb(255, 200, 80) : rgb(255, 150, 60);
    int sx = (ph == PH_DAWN) ? SHORE_W + 30 : W - 50;
    draw_sun(ctx, sx, WL_HIGH - 14, 6, sc);
    if (ph == PH_DUSK) draw_moon(ctx, 44, 34, 9, age);
  }

  // ---- shore: grass top + dirt cross-section with speckles + outline ----
  GColor grass = rgb(60, 200, 80);
  GColor grassd = rgb(30, 150, 50);
  GColor dirt = rgb(165, 105, 50);
  GColor dirtd = rgb(115, 65, 25);
  px_rect(ctx, 0, WL_HIGH, SHORE_W, WL_LOW + 8 - WL_HIGH, dirt);
  // dirt speckles (dither)
  for (int i = 0; i < SHORE_W / 6; i++) {
    int sx = hash1(i * 17) % (SHORE_W - 4);
    int sy = WL_HIGH + 4 + hash1(i * 31) % (WL_LOW - WL_HIGH);
    px_rect(ctx, sx, sy, 2, 2, dirtd);
  }
  // grass top band + outline edge
  px_rect(ctx, 0, WL_HIGH - 8, SHORE_W, 8, grass);
  px_rect(ctx, 0, WL_HIGH - 1, SHORE_W, 1, grassd);
  // grass tufts
  for (int i = 0; i < SHORE_W / 8; i++) {
    px_rect(ctx, i * 8 + (i % 3), WL_HIGH - 11, 2, 3, rgb(110, 235, 120));
  }
  // right edge outline where shore meets water
  px_rect(ctx, SHORE_W - 1, WL_HIGH - 8, 1, WL_LOW + 8 - WL_HIGH + 8, dirtd);

  // ---- water level (rises around lunar transits) ----
  double wl = 0.5;
  if (fresh) {
    int t1 = s_data.transit_up, t2 = s_data.transit_down;
    int now = now_minutes();
    if (t1 >= 0 || t2 >= 0) {
      int best = 720;
      int ts[2] = { t1, t2 };
      for (int i = 0; i < 2; i++) {
        if (ts[i] < 0) continue;
        int d = abs(now - ts[i]);
        if (d > 720) d = 1440 - d;
        if (d < best) best = d;
      }
      if (best > 372) best = 372;
      wl = 0.5 + 0.5 * cos(M_PI * ((double)best / 372.0));
      if (wl < 0) wl = 0;
    }
  }
  int wl_y = WL_HIGH + (int)((WL_LOW - WL_HIGH) * (1.0 - wl));

  // ---- water: 3 bands + surface highlight + dither ripples + depth shadow ----
  GColor w_surf = (ph == PH_NIGHT) ? rgb(120, 160, 220) : rgb(200, 245, 250);
  GColor w_main = (ph == PH_NIGHT) ? rgb(20, 70, 140)  :
                  (ph == PH_DAY)   ? rgb(0, 175, 220)  : rgb(0, 140, 200);
  GColor w_deep = (ph == PH_NIGHT) ? rgb(10, 35, 80)   : rgb(0, 95, 150);
  px_rect(ctx, SHORE_W, wl_y, W - SHORE_W, 3, w_surf);                     // surface
  px_rect(ctx, SHORE_W, wl_y + 3, W - SHORE_W, SCENE_H - wl_y - 3, w_main);
  px_rect(ctx, SHORE_W, SCENE_H - 16, W - SHORE_W, 16, w_deep);            // depths
  // dither ripple rows (denser in rain)
  int step = (weather >= 2) ? 6 : 12;
  int rows = (weather >= 2) ? 3 : 2;
  for (int r = 0; r < rows; r++) {
    int ry = wl_y + 4 + r * 4;
    for (int x = SHORE_W + (r % 2) * 3; x < W; x += step) {
      if (((x / step) + s_frame + r) % 2 == 0)
        px_rect(ctx, x, ry, 3, 1, w_surf);
    }
  }

  // ---- fish (solunar state visualization) ----
  int water_h = SCENE_H - wl_y;
  GColor fish_c[3]  = { rgb(245, 130, 70), rgb(245, 190, 190), rgb(180, 240, 180) };
  GColor belly_c[3] = { rgb(255, 210, 160), rgb(255, 235, 225), rgb(235, 255, 230) };
  for (int i = 0; i < 3; i++) {
    int dir = (i % 2 == 0) ? 1 : -1;
    int speed = (ps == PERIOD_NONE) ? 1 : 2;
    int range = W - SHORE_W - 30;
    int fx = SHORE_W + 12 + ((s_frame * speed + i * 37) % range);
    if (dir < 0) fx = SHORE_W + 12 + (range - ((s_frame * speed + i * 37) % range));
    int fy;
    if (ps == PERIOD_MAJOR && i == 0) {
      // Jumping fish: leap cycle over 8 frames with splash particles.
      int cyc = s_frame % 8;
      int jh = (int)(18.0 * sin(M_PI * cyc / 7.0));
      fy = wl_y - 8 - jh;
      draw_fish(ctx, fx, fy, dir, fish_c[i], belly_c[i], s_frame);
      if (cyc <= 1 || cyc >= 6) {
        for (int k = 0; k < 6; k++)
          px_rect(ctx, fx - 8 + k * 3, wl_y - 2 - (k % 4), 2, 2, cream());
      }
      continue;
    }
    if (ps == PERIOD_MAJOR || ps == PERIOD_MINOR) {
      fy = wl_y + 7 + i * 8;
      if (ps == PERIOD_MINOR && (s_frame + i) % 5 == 0) fy -= 2;
    } else {
      fy = wl_y + water_h - 16 - i * 7;
    }
    if (fy + 10 > SCENE_H) fy = SCENE_H - 12;
    draw_fish(ctx, fx, fy, dir, fish_c[i], belly_c[i], s_frame);
  }

  // ---- fisherman + rod (anchor, always present) ----
  bool bent = (ps == PERIOD_MAJOR);
  draw_fisherman(ctx, 14, WL_HIGH - 24, bent, wl_y);
  if (ps == PERIOD_MAJOR) {
    draw_bubble(ctx, 32, WL_HIGH - 44, "!");
  } else if (ps == PERIOD_NONE && fresh) {
    if (s_frame % 4 < 2) draw_bubble(ctx, 32, WL_HIGH - 44, "Z");
  }

  // ---- rain / snow overlay ----
  if (weather == 2 || weather == 3) {
    for (int i = 0; i < 18; i++) {
      int x = (hash1(i * 53) + s_frame * 7) % W;
      int y = (hash1(i * 97) + s_frame * 29) % wl_y;
      if (weather == 3) px_rect(ctx, x, y, 2, 2, GColorWhite);
      else px_rect(ctx, x, y, 1, 3, GColorWhite);
    }
  }

  // ---- big outlined pixel time + date + score stars (no HUD box) ----
  time_t now_t = time(NULL);
  struct tm *lt = localtime(&now_t);
  char tbuf[8];
  if (clock_is_24h_style()) snprintf(tbuf, sizeof(tbuf), "%02d:%02d", lt->tm_hour, lt->tm_min);
  else {
    int h12 = lt->tm_hour % 12; if (h12 == 0) h12 = 12;
    snprintf(tbuf, sizeof(tbuf), "%d:%02d", h12, lt->tm_min);
  }
  draw_px_string(ctx, TM_X, TM_Y, tbuf, 4, cream(), ink());

  static const char *wd[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
  char dbuf[20];
  snprintf(dbuf, sizeof(dbuf), "%s %02d.%02d", wd[lt->tm_wday],
           lt->tm_mon + 1, lt->tm_mday);
#if defined(PBL_RECT)
  int dx = TM_X;
#else
  int dx = W / 2 - px_string_width(dbuf, 2) / 2;
#endif
  draw_px_string(ctx, dx, TM_Y + 24, dbuf, 2, cream(), ink());

  // Activity stars under the date (gold, ink outline; gray when no data).
  int score = fresh ? s_data.score : -1;
  double stars = (score >= 0) ? score / 20.0 : 0;
#if defined(PBL_RECT)
  int st_x = TM_X;
#else
  int st_x = W / 2 - 28;
#endif
  for (int i = 0; i < 5; i++) {
    GColor c = (score < 0) ? rgb(130, 120, 140)
             : (stars > i) ? rgb(255, 200, 0) : rgb(130, 120, 140);
    draw_star_shape(ctx, st_x + 6 + i * 11, TM_Y + 42, 4, c, ink());
    if (score >= 0 && stars > i && stars < i + 1)
      px_rect(ctx, st_x + 6 + i * 11, TM_Y + 38, 5, 9, sky_bot); // half
  }

  // ---- status strip (cream, ink borders, pixel text + mini fish icon) ----
  GColor strip_bg = s_invert ? ink() : cream();
  GColor strip_fg = s_invert ? cream() : ink();
  px_rect(ctx, 0, STRIP_Y, W, 16, strip_bg);
  px_rect(ctx, 0, STRIP_Y, W, 2, strip_fg);
  px_rect(ctx, 0, STRIP_Y + 14, W, 2, strip_fg);
  char msg[40];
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
  int mw = px_string_width(msg, 2);
  int mx = (W - mw - 14) / 2;
  draw_px_plain(ctx, mx + 14, STRIP_Y + 4, msg, 2, strip_fg);
  // mini fish glyph left of the text
  px_rect(ctx, mx + 4, STRIP_Y + 6, 6, 4, strip_fg);
  px_rect(ctx, mx + 2, STRIP_Y + 7, 2, 2, strip_fg);

  // ---- bottom info bar (ink bar, icons + values) ----
  GColor info_bg = s_invert ? cream() : ink();
  GColor info_fg = s_invert ? ink() : cream();
  px_rect(ctx, 0, INFO_Y, W, 18, info_bg);
  int ix = 8;
  if (fresh && s_data.sunrise_min >= 0 && s_data.sunset_min >= 0) {
    char b1[8], b2[8], ib[12];
    fmt_time(s_data.sunrise_min, b1, sizeof(b1));
    fmt_time(s_data.sunset_min, b2, sizeof(b2));
    draw_sun(ctx, ix + 4, INFO_Y + 9, 3, rgb(255, 215, 60));
    snprintf(ib, sizeof(ib), "%s", b1);
    draw_px_plain(ctx, ix + 10, INFO_Y + 6, ib, 1, info_fg);
    ix += 10 + px_string_width(ib, 1) + 12;
    draw_sun(ctx, ix + 4, INFO_Y + 9, 3, rgb(255, 150, 60));
    snprintf(ib, sizeof(ib), "%s", b2);
    draw_px_plain(ctx, ix + 10, INFO_Y + 6, ib, 1, info_fg);
    ix += 10 + px_string_width(ib, 1) + 12;
    draw_moon(ctx, ix + 4, INFO_Y + 9, 3, age);
    snprintf(ib, sizeof(ib), "%d%%", (int)s_data.moon_illum);
    draw_px_plain(ctx, ix + 10, INFO_Y + 6, ib, 1, info_fg);
  } else {
    draw_px_plain(ctx, ix, INFO_Y + 6, "--", 1, info_fg);
  }
  // Score at the right edge: star glyph + value
  if (fresh) {
    char scb[12];
    snprintf(scb, sizeof(scb), "%d", (int)s_data.score);
    int sw = px_string_width(scb, 1);
    draw_star_shape(ctx, W - 8 - sw - 10, INFO_Y + 9, 4, rgb(255, 200, 0), ink());
    draw_px_plain(ctx, W - 6 - sw, INFO_Y + 6, scb, 1, info_fg);
  }

  // ---- 24h solunar band (bottom edge, 8px) ----
  px_rect(ctx, 0, BAND_Y, W, 8, ink());
  int now = now_minutes();
  for (int hh = 0; hh < 24; hh++) {
    int cell_x = hh * W / 24;
    int cell_w = W / 24;
    int kind = 0;
    int mid = hh * 60 + 30;
    for (int i = 0; i < 2; i++) {
      if (fresh && in_period(mid, s_data.min_s[i], s_data.min_e[i])) kind = 1;
      if (fresh && in_period(mid, s_data.maj_s[i], s_data.maj_e[i])) kind = 2;
    }
    if (kind == 2) px_rect(ctx, cell_x, BAND_Y, cell_w - 1, 8, rgb(255, 180, 60));
    else if (kind == 1) px_rect(ctx, cell_x, BAND_Y + 4, cell_w - 1, 4, rgb(130, 210, 110));
  }
  px_rect(ctx, now / 60 * W / 24 + 1, BAND_Y, 2, 2, rgb(255, 70, 70));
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
  GColor bg = s_invert ? cream() : ink();
  GColor fg = s_invert ? ink() : cream();
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_rect(ctx, b, 0, GCornerNone);
  // Cream rounded frame in the reference card style.
  graphics_context_set_stroke_color(ctx, fg);
  graphics_draw_rect(ctx, GRect(5, 5, b.size.w - 10, b.size.h - 10));

  int y = 14;
  int tw = px_string_width("== TODAY ==", 2);
  draw_px_string(ctx, (b.size.w - tw) / 2, y, "== TODAY ==", 2, fg,
                 s_invert ? cream() : rgb(120, 100, 140));
  y += 16 + 10;
  char line[48], a[8], e[8];
  int lx = 16;

  if (!fresh) {
    int w1 = px_string_width("WAITING FOR", 2);
    int w2 = px_string_width("GPS DATA...", 2);
    draw_px_plain(ctx, (b.size.w - w1) / 2, y + 20, "WAITING FOR", 2, fg);
    draw_px_plain(ctx, (b.size.w - w2) / 2, y + 34, "GPS DATA...", 2, fg);
    y += 56;
  } else {
    const char *lbl[4] = { "MAJOR", "MAJOR", "MINOR", "MINOR" };
    int32_t ss[4] = { s_data.maj_s[0], s_data.maj_s[1], s_data.min_s[0], s_data.min_s[1] };
    int32_t ee[4] = { s_data.maj_e[0], s_data.maj_e[1], s_data.min_e[0], s_data.min_e[1] };
    for (int i = 0; i < 4; i++) {
      if (ss[i] < 0) continue;
      fmt_time(ss[i], a, sizeof(a));
      fmt_time(ee[i], e, sizeof(e));
      snprintf(line, sizeof(line), "%s  %s-%s", lbl[i], a, e);
      GColor dot = (i < 2) ? rgb(255, 180, 60) : rgb(130, 210, 110);
      px_rect(ctx, lx, y + 2, 8, 8, dot);
      draw_px_plain(ctx, lx + 14, y, line, 2, fg);
      y += 16;
    }
    fmt_time(s_data.moonrise_min, a, sizeof(a));
    fmt_time(s_data.moonset_min, e, sizeof(e));
    snprintf(line, sizeof(line), "RISE %s  SET %s", a, e);
    draw_px_plain(ctx, lx, y, line, 2, fg);
    y += 16;
    fmt_time(s_data.transit_up, a, sizeof(a));
    fmt_time(s_data.transit_down, e, sizeof(e));
    snprintf(line, sizeof(line), "TRANSIT %s / %s", a, e);
    draw_px_plain(ctx, lx, y, line, 2, fg);
    y += 16;
  }

  double age = fresh ? s_data.moon_age_x100 / 100.0 : moon_age_days(time(NULL));
  double ill = fresh ? s_data.moon_illum / 100.0 : (1 - cos(2 * M_PI * age / SYNODIC_D)) / 2;
  int pidx = (int)(age / (SYNODIC_D / 8) + 0.5) % 8;
  draw_moon(ctx, lx + 6, y + 6, 5, age);
  snprintf(line, sizeof(line), "%s", phase_name(pidx));
  draw_px_plain(ctx, lx + 16, y, line, 2, fg);
  y += 16;
  int age_x10 = (int)(age * 10 + 0.5);
  snprintf(line, sizeof(line), "AGE %d.%dd  ILLUM %d%%", age_x10 / 10,
           age_x10 % 10, (int)(ill * 100 + 0.5));
  draw_px_plain(ctx, lx, y, line, 2, fg);
  y += 16;
  if (fresh) {
    snprintf(line, sizeof(line), "SCORE %d/100", (int)s_data.score);
    draw_px_plain(ctx, lx, y, line, 2, fg);
    y += 16;
    if (s_show_press && s_data.press_valid) {
      const char *tr = s_data.press_trend == 1 ? "UP" :
                       s_data.press_trend == 2 ? "DOWN" : "STEADY";
      snprintf(line, sizeof(line), "PRESS %d.%dhPa %s", (int)(s_data.press_x10 / 10),
               (int)(s_data.press_x10 % 10), tr);
      draw_px_plain(ctx, lx, y, line, 2, fg);
      y += 16;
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
