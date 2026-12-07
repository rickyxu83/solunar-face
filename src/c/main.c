/**
 * Solunar v0.2.1 — "Drifting Cove" pixel-art fishing & tide watchface.
 *
 * Data layer and five-factor scene logic are identical to v0.1.0 / v0.2.0:
 *   - day phase (night/dawn/day/dusk) from real sunrise/sunset
 *   - moon shape from real moon phase (computed on-watch, no location needed)
 *   - weather from Open-Meteo (clear/cloudy/rain/snow) -> clouds, rain/snow & lighthouse
 *   - water level rises/falls around lunar transit times -> boat & pier tide-gauge
 *   - fish + angler react to Major/Minor/Calm solunar periods
 *
 * v0.2.1 completely reinvents the visual presentation as a warm cozy pixel-game
 * split-level boat & underwater aquarium diorama:
 *   - Top-center beveled 5x7 arcade pixel clock + compact date badge
 *   - Atmospheric dithered sky + distant coastal headland & working lighthouse
 *   - Wooden pier tide-post with H/M/L hash marks for real lunar water level
 *   - Rocking wooden fishing skiff with glowing bow lantern & straw-hat angler
 *   - Full-width underwater cross-section with light shafts, kelp, sandy seabed
 *     and detailed 22x12 / 26x15 pixel fish
 *   - Unified RPG dark-slate & warm-gold framed footer dock (unclipped on round)
 */

#include <pebble.h>
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "lang_i18n.h"
#include "rtw_path.h"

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
  int32_t weather;        // 0 clear, 1 cloudy, 2 rain, 3 snow, 4 fog, 5 storm, 6 overcast
  int32_t weather_valid;
} SolData;

enum {
  WX_CLEAR    = 0,
  WX_CLOUDY   = 1,
  WX_RAIN     = 2,
  WX_SNOW     = 3,
  WX_FOG      = 4,
  WX_STORM    = 5,
  WX_OVERCAST = 6
};

static bool wx_is_low_vis(int w) {
  return (w == WX_RAIN || w == WX_SNOW || w == WX_FOG || w == WX_STORM);
}

static bool wx_hides_sun(int w) {
  return (w != WX_CLEAR && w != WX_CLOUDY);
}

static bool wx_is_choppy(int w) {
  return (w == WX_RAIN || w == WX_SNOW || w == WX_STORM);
}

#define PERSIST_INVERT          1
#define PERSIST_PRESS           2
#define PERSIST_DATA            3
#define PERSIST_ANIM_RATE       4   // legacy (v0.1.1..v0.1.12); read-only migration source
#define PERSIST_ANIM_TRIGGER    5   // legacy retired; never reuse
#define PERSIST_DATA_REFRESH    6
#define PERSIST_SMART_LIGHT     7
#define PERSIST_ANIM_MODE       8   // v0.1.13: 0 off, 1 while looking (default)
#define PERSIST_RAISE_SENS      9   // v0.1.15: 0 conservative (default), 1 normal, 2 aggressive
#define PERSIST_SLEEP_PAUSE     10  // v0.1.15: 0 off, 1 pause in deep sleep (default)
#define PERSIST_ANIM_DURATION   11  // v0.1.16: 5, 8 (default), 15 seconds, or 0 (until look away)
#define PERSIST_LANG            12  // v0.1.17: LangId 0..13 (default LANG_EN until saved via Clay)
#define PERSIST_DIAG            13  // v0.1.18: Smart Raise Light diagnostics (Suunto v0.9.28 port)
#define PERSIST_DIAG_UPLOAD     14  // v0.1.27 private: 0 off (default), 1 test mode real-time upload
#define PERSIST_DIAG_SESSION    15  // v0.1.27 private: uint32 session id (epoch seconds when turned on)
#define PERSIST_LOWER_OFF       16  // v0.1.35 RTW exp: 0 off, 1 lower-off backlight cut (default ON)
#define DIAG_MAGIC              0xD1A6028u

enum {
  ANIM_MODE_OFF     = 0,
  ANIM_MODE_LOOKING = 1
};

#define ANIM_FPS               4
#define ANIM_FRAME_MS          250   // 4 fps playback (0.25 s per tick) while looking
#define ANIM_DURATION_DEFAULT  8     // 8 s default single-session playback cap (0 = until look away)
#define GAZE_AWAY_FREEZE_MS    1500  // freeze ~1.5 s after lowering wrist away
#define INTERACT_WINDOW_MS     10000 // ~10 s playback fallback window on interaction
#define GAZE_POSE_DEBOUNCE     3     // 3 * 20 ms = 60 ms sustained pose change

// Always-on 50 Hz bezel-tap detector (batch 5 -> 100 ms latency, 20 ms/sample):
// sole detail-page trigger, with waveform discrimination (pulse width <= 60 ms,
// rapid tail decay, gravity-vector rotation <= 18 deg), +/-300 ms wrist-raise
// guardrail (<= 26 deg), and 900 ms cooldown.
// Also feeds gaze viewing-pose animation (AnimMode = While looking) & Smart Raise Light.
#define TOGGLE_COOLDOWN_MS       900   // lockout after toggle so bounce cannot re-trigger
#define TAP_VIEW_GRACE_MS        1500  // Defense 3: allow opening detail up to 1.5 s after viewing pose
#define DETAIL_AUTO_EXIT_MS      5000  // Defense 4: auto-exit detail page after 5 s continuously away
#define WRIST_VIEW_Z_MAX        -580   // watch face roughly facing viewer (mg)
#define WRIST_AWAY_Z_MIN        -350   // watch tilted away from viewer (mg)

#define BEZEL_ACCEL_BATCH_SIZE   5
#define BEZEL_JERK1_THRESH       185   // mg 20 ms L1 delta (v0.1.27 calibrated: 260 -> 185 for split 200/260 mg taps)
#define BEZEL_AXIS_THRESH        125   // mg 20 ms single-axis spike (v0.1.27: 200 -> 125 for 65/35 50 Hz split)
#define BEZEL_JERK2_THRESH       240   // mg 40 ms 2-sample peak-capture L1 delta (v0.1.27: 360 -> 240)
#define BEZEL_JERK2_MIN1          90   // mg active 20 ms edge accompanying 40 ms peak (v0.1.27: 130 -> 90)
#define BEZEL_HIST_LEN           52    // 1040 ms pre-event ring buffer at 50 Hz (covers 1 s long rotation guardrail; v0.1.29)
#define BEZEL_EVAL_SAMPLES       5     // 100 ms short waveform evaluation window (v0.1.6)
#define BEZEL_GUARD_POST_SAMPLES 15    // 300 ms post-onset guardrail window at 50 Hz
#define BEZEL_GUARD_MIN_COS      0.927 // cos(22 deg): wrist-raise guardrail across +/-300 ms (v0.1.27: 26 -> 22 deg)
#define BEZEL_LONG_WIN_SAMPLES   50    // 1.0 s pre-onset window (10 x 100 ms smoothed chunks; v0.1.29)
#define BEZEL_LONG_CHUNK_N        5    // 100 ms per chunk (5 * 20 ms) to average out hand tremor
#define BEZEL_LONG_MAX_DEG       38    // max 1 s cumulative smoothed rotation (deg) before tap onset (v0.1.29 calibrated)
#define BEZEL_POST_SETTLE_MAX_DEG 8    // max post-tap drift (+100..+300 ms) between post100 & gpost (v0.1.29 hybrid)
#define BEZEL_WIDTH_DEV_THRESH   110   // mg L1 deviation from pre-baseline counted as active pulse (v0.1.27: 130 -> 110)
#define BEZEL_MAX_WIDTH_SAMPLES  3     // max 3 active samples (<= 60 ms); rejects 200ms+ wrist raise
#define BEZEL_MIN_IMPULSE_MG     195   // mg min 2-sample onset L1 sum (rejects <=130 mg typing chatter; v0.1.27)
#define BEZEL_TAIL_MAX_JERK      150   // mg max L1 jerk in quiet pre (-200..-40 ms) & post (+80..+240 ms) windows
#define BEZEL_QUIET_END_SAMPLE   12    // +240 ms end of post-tap quiet tail check (rejects continuous typing)
#define BEZEL_MIN_COS_ANGLE      0.966 // cos(15 deg): max gravity rotation across ~220 ms event window (v0.1.27: 18 -> 15 deg)

// Smart Raise Light (v0.1.15 Suunto Core Like v0.9.28 port; v0.1.19–0.1.22 tuning):
// dual-path detection on the 50 Hz accelerometer stream (single arbiter + global cooldown).
// Path A (primary, standing/sitting/walking): full-vector viewing cone centered at
//   V_std = (0, -342, -940) (20 deg pitch toward viewer, symmetric in X) on 2-sample FIR vector:
//   exit/re-arm >= 38/45/52 deg -> enter <= 24/30/36 deg -> drift-bounded hold
//   (< 10 deg / <= 450 mg shock on 2-sample FIR across 200/160/120 ms, gait & driving tolerant) ->
//   confirmation window with early-exit (v0.1.26/v0.1.28): min 120 ms if 160 ms EMA disp < 2.0 deg
//   OR min 200 ms if 480 ms half-means M1,M2 stay inside enter cone with < 3.5 deg drift (gait);
//   max 360/300/200 ms cap; <= 200 ms rim-bounce grace while > exit cone; exit -> transit veto.
// Path B (secondary, lying down; disabled in Conservative tier):
//   relative rotation vs a still-window-refreshed baseline (8 samples, L1 drift <= 40 mg,
//   outside viewing pose only) that freezes on rotation start, then RTW-style confirmation (v0.1.25):
//   (1) >= 35/32 deg within 2 s, (2) EMA angle plateau (alpha=0.30, <2.5 deg across 200 ms,
//   max 900 ms else timeout veto), (2.5) 0.20 s post-plateau gap (>10 deg drift cancels into
//   fresh attempt), (3) 0.40 s confirm window: every tick must stay >= raise angle & <= 10 deg
//   from plateau (else cancel, no veto); tremor RMS >= 25 mg skips first 3 samples (60 ms);
//   any 160 ms dead-still slice (< 10 mg) -> dead-still veto & re-anchor.
// Deep-sleep pause: while Pebble Health reports HealthActivityRestfulSleep, accel sampling
//   is fully unsubscribed; restored cleanly on wake.
// Calls light_enable_interaction() only; NEVER calls light_enable(false).
#define WRA_AWAY_Z_MIN        -350
#define WRA_VIEW_Z_MAX        -580
#define WRA_STD_X                0
#define WRA_STD_Y             -342   // -sin(20 deg) * 1000: natural pitch toward viewer
#define WRA_STD_Z             -940   // -cos(20 deg) * 1000: watch face up toward eyes
#define WRA_SETTLE_DEV         450   // mg L1 shock guard on 2-sample FIR (v0.1.28: 200 -> 450 tolerates vertical footstep bounce)
#define WRA_MAX_Y_MG             0   // v0.1.33 D1: Path A cone entry & fire re-check require pa_fy <= 0 (39/39 real A triggers y <= -223; kills all y>0 lying wiggle/lower leaks)
#define WRA_HOLD_DRIFT_COS  0.9848   // cos(10.0 deg): hold angular drift on 2-sample FIR (v0.1.28: 8 -> 10 deg gait sway)
#define WRA_EMA_ALPHA         0.30   // EMA smoothing for Path A settled-proof & gait mean-pose ring
#define WRA_CONFIRM_MIN_N        4   // 80 ms minimum confirm window before crisp early-exit (v0.1.31 R4b; 160 ms EMA <2.0 deg unchanged)
#define WRA_CRISP_WIN            9   // last 9 samples = 160 ms (~150 ms) crisp settled window at 50 Hz
#define WRA_SETTLED_RING        30   // 30 samples = 600 ms EMA ring (160 ms crisp + overlapping 480 ms stride-canceling means; v0.1.30)
#define WRA_SETTLED_MAX_X10     20   // < 2.0 deg total displacement relative to 160 ms window start -> crisp settled
#define WRA_GAIT_CONF_MIN       10   // 200 ms min confirm before gait mean-pose early-exit can fire (v0.1.28)
#define WRA_GAIT_MEAN_X10       25   // < 2.5 deg angle between overlapping 480 ms means M1[-600..-120] & M2[-480..0] (<21 deg/s; v0.1.30)
#define WRA_GAIT_HOLD_MIN_N     14   // 280 ms post-entry samples required before gait hold track can promote (v0.1.30)
#define WRA_GAIT_HOLD_CHUNK_N    5   // 100 ms sub-chunk (5 * 20 ms) for 3-chunk non-monotonic/net-drift check (v0.1.30)
#define WRA_GAIT_HOLD_NET_X10   75   // < 7.5 deg net angle between 1st and 3rd 100 ms chunks -> gait-stable hold (v0.1.30)
#define WRA_GAIT_RAD_T2_X10     14   // <= 1.4 deg outward radial increase over 180 ms (<= 7.8 deg/s; v0.1.30 review amendment)
#define WRA_GAIT_RAD_STRIDE_X10  9   // <= 0.9 deg outward radial increase over 120 ms stride means (<= 7.5 deg/s; v0.1.30)
#define WRA_HOLD_DIP_GRACE_N    10   // <= 200 ms pure freeze rim-dip grace during hold/gait track (> exit_cos; v0.1.30)
#define WRA_HOLD_DIP_DECAY_N    20   // 200-400 ms soft settle-decay (-2/tick, clear post_n, require enter_cos) before hard reset (> exit_cos; v0.1.31 C2)
#define WRA_CONFIRM_GRACE_N     10   // <= 200 ms brief rim-bounce grace during confirm (only while > exit_cos)
#define WRB_STILL_JERK_MG      150
#define WRB_REFILL_SAMPLES       8   // 160 ms fast refill outside VIEW_ZONE_B_V2 (v0.1.32 P0b)
#define WRB_REFILL_SLOW_SAMPLES 100  // 2.0 s flat-chest/bed refill inside VIEW_ZONE_B_V2 (>20 deg from last light)
#define WRB_REFILL_DRIFT_MG     45   // 2-sample FIR L1 drift tolerance for chest breathing + MEMS noise (v0.1.32)
#define WRB_CHEST_Z_MAX       -550   // Manifold-1 z ceiling & chest/horizontal anchor cutoff (v0.1.33 D2)
#define WRB_VIEW_Y_MAX         260   // M1 face-up y ceiling (+260, v0.1.33 D2; keeps HIST#2 y=+244, blocks y>=+426/+513/+520)
#define WRB_M2_Y_MAX          -600   // M2 supine eye-level: y <= -600 (v0.1.33 D2)
#define WRB_M2_Z_MAX           550   // M2 z range: -550 (WRB_CHEST_Z_MAX) .. +550
#define WRB_M2_X_ABS           550   // M2 |x| <= 550
#define WRB_M2_MIN_ROT_X10     350   // M2 requires >= 35 deg cumulative rotation vs anchor (v0.1.33 D2)
#define WRB_SIDE_X_MIN        -650   // explicit reject region: side-sleep rest pose x < -650 && z > -550 (v0.1.33 D2)
#define WRB_VIEW_EXIT_Z       -480   // s_b_viewing hysteresis exit z (prevents HIST#2 secondary deadlock)
#define WRB_VIEW_EXIT_Y        380   // s_b_viewing hysteresis exit y (prevents HIST#2 secondary deadlock)
#define WRB_CHEST_RAISE_X10    140   // 14.0 deg contextual chest-baseline threshold (v0.1.33 A1; 18 deg deterministically killed 15.1/17.1/17.2)
#define WRB_CHEST_ST1_N        100   // 2.0 s Stage-1 window for chest baseline (v0.1.33 D4; was 1.2 s)
#define WRB_RAISE_WINDOW_N     140   // 2.8 s Stage-1 window for bed/side/hanging baseline (v0.1.33 D4; was 2.0 s)
#define WRB_RAISE_WINDOW_MS   2800   // 2.8 s legacy reference
#define WRB_EMA_ALPHA         0.30   // Stage 2: EMA smoothing factor for angle plateau detection
#define WRB_PLATEAU_SAMPLES     10   // Stage 2: 200 ms plateau window (10 * 20 ms at 50 Hz)
#define WRB_PLATEAU_MAX_X10     40   // Stage 2: max theta span < 4.0 deg (v0.1.33 D4; RAW#325 hover damping 2.51 deg was killed by 2.5)
#define WRB_WAIT_TIMEOUT_N      70   // Stage 2: 1400 ms base timeout (v0.1.33 D4; was 900 ms)
#define WRB_WAIT_EXT_BED_N     180   // Stage 2: 3600 ms progress-OR-converge extension cap (bed/side baseline)
#define WRB_WAIT_EXT_CHEST_N   160   // Stage 2: 3200 ms progress-OR-converge extension cap (chest baseline)
#define WRB_TOTAL_CAP_BED_N    180   // Stage 1+2 unified total budget: 3.6 s (v0.1.33 D4)
#define WRB_TOTAL_CAP_CHEST_N  160   // Stage 1+2 unified total budget: 3.2 s (v0.1.33 D4)
#define WRB_PROG_STEP_X10       35   // P1 monotonic progress step: +3.5 deg
#define WRB_PROG_STALL_N        25   // P1 stall grace: 500 ms (v0.1.33 D4; extension = progress OR converge)
#define WRB_EXT_MIN_DEG_X10    350   // P1 bed-tier extension cumulative rotation floor: >= 35 deg (v0.1.33 D4; was 60)
#define WRB_RATE_FLOOR_LARGE_X10 24   // >= 2.4 deg / 200 ms (12 deg/s): large raises max_deg >= 45 or end in M2 (v0.1.33 D4/A4).
                                       // CONFLICT RESOLUTION vs A4's 10 deg/s: 10 deg/s deterministically re-admits the
                                       // HALF2_side_56d_3.5s half-asleep replay sample (smoothed peak 11.5 deg/s, end pose
                                       // in M1 manifold) violating the "half-asleep x3 = 0" red line; 12 deg/s > real
                                       // half-asleep max 11.5 deg/s and true slow raises are >=31.5 deg/s. Tightened, not
                                       // loosened; reported in notes.
#define WRB_RATE_FLOOR_SMALL_X10 28   // >= 2.8 deg / 200 ms (14 deg/s): small chest M1 raises (v0.1.33 D4)
#define WRB_RATE_HIST_N         11   // 200 ms (10 intervals) sliding theta history for peak angular velocity
#define WRB_POSE_CEIL_LYING_X10 485  // M1 lying end-pose ceiling: KEPT at 48.5 deg (v0.1.32 value).
                                     // CONFLICT vs build brief D2 (50 deg): 50 deg deterministically re-admits
                                     // the 15:30:42 bed-drop false light (end pose 49.8 deg) which violates the
                                     // brief's own "bed/drop 0 false lights" red line; 48.5 keeps max true-raise
                                     // sample HIST#1=47.1 inside. Reported in notes; resolved conservative.
#define WRB_POSE_CEIL_HANG_X10  420  // M1 hanging/sitting ceiling: 42.0 deg (when y_b >= 750)
#define WRB_HANG_Y_MIN         750   // Hanging-arm baseline threshold
#define WRB_REST_ANCH_K          4   // P5 K=4 most recent fresh resting anchors (v0.1.33 D1)
#define WRB_REST_VETO_X10      200   // P5 return-to-rest veto radius: <= 20.0 deg (v0.1.33 D1)
#define WRB_REST_RETURN_GAP_X10 100  // A2 return-leg signature: veto only when apex-end >= 10 deg (v0.1.33 A2)
#define WRB_DROOP_GAP_X10      100   // A3 fire-time droop guard: end theta >= max_deg - 10 deg required
#define WRB_M2_VIEW_GUARD_X10  200   // M2 anti-deadlock: never re-anchor within 20 deg of last light
#define WRB_IDLE_MOVE_X10       40   // D3 dynamic idle move: >= 4.0 deg / 400 ms (10 deg/s) -> Stage 1 (replaces static >=6 deg lock)
#define WRB_IDLE_STILL_X10      25   // D3 true-stillness: < 2.5 deg / 400 ms allows refill
#define WRB_POSE_RING_N         40   // 800 ms 50 Hz pose EMA ring (D3 idle-move + A5 settle-verify)
#define WRB_DELAY_SAMPLES       10   // Stage 2.5: 0.20 s post-plateau settling gap (10 * 20 ms; v0.1.25 RTW)
#define WRB_DELAY_DRIFT_X10    100   // Stage 2.5/3: cancel if smoothed vector leaves plateau by > 10.0 deg
#define WRB_CONFIRM_SAMPLES     20   // Stage 3: 0.40 s confirmation window (20 * 20 ms)
#define WRB_CONFIRM_SKIP         3   // Stage 3: skip first 3 samples (60 ms) in tremor RMS (RTW arrival transient)
#define WRB_TREMOR_RMS_MG       25   // Stage 3: remaining-sample hand-tremor RMS >= 25 mg (unchanged)
#define WRB_DEAD_SLICE_SAMPLES   8   // Stage 3: ~150 ms dead-still sub-slice (8 * 20 ms = 160 ms)
#define WRB_DEAD_RMS_MG         10   // Stage 3: dead-still slice RMS < 10 mg -> veto!

static SolData s_data;
static bool s_weather_live = false;                 // live weather received in this session
static bool s_invert = false;
static bool s_show_press = true;
static bool s_smart_light = true;                   // Smart Raise Light (default ON for new users)
static int s_raise_sens = 0;                        // 0 Conservative (default), 1 Normal, 2 Aggressive
static bool s_sleep_pause = true;                   // Deep-sleep pause (default ON)
static bool s_lower_off = true;                     // v0.1.35 RTW exp: controlled lower-off (default ON)
static bool s_in_deep_sleep = false;
static bool s_accel_subscribed = false;
static bool s_health_subscribed = false;
static int s_anim_mode = ANIM_MODE_LOOKING;         // 0 off, 1 while looking (default)
static int s_anim_duration_sec = ANIM_DURATION_DEFAULT; // 5, 8 (default), 15, or 0 (until look away)
static int s_data_refresh = 30;                     // 15, 30 (default), 60 minutes
static LangId s_lang = LANG_EN;                     // Watch display language (default EN; follows Clay Lang)
static GFont s_font_cjk = NULL;
static GFont s_font_lat = NULL;

static GFont watch_i18n_font(void) {
  if (WATCH_I18N[s_lang].use_cjk_font) {
    if (!s_font_cjk) {
      s_font_cjk = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_I18N_CJK_13));
    }
    return s_font_cjk;
  }
  if (!s_font_lat) {
    s_font_lat = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_I18N_LAT_13));
  }
  return s_font_lat;
}

static int normalize_raise_sens(int v) {
  if (v < 0 || v > 2) return 0;
  return v;
}

static int wra_settle_samples(void) {
  // v0.1.22 drift-bounded hold window (anchor + N intervals at 50 Hz):
  // Conservative 200 ms (11) / Normal 160 ms (~150 ms, 9) / Aggressive 120 ms (7)
  static const int v[3] = { 11, 9, 7 };
  return v[s_raise_sens];
}

static int wra_confirm_samples(void) {
  // v0.1.25 delayed confirmation window after hold (at 50 Hz):
  // Conservative 360 ms (~350 ms, 18) / Normal 300 ms (15) / Aggressive 200 ms (10)
  static const int v[3] = { 18, 15, 10 };
  return v[s_raise_sens];
}

static double wra_confirm_cos(void) {
  // v0.1.25 stay-inside boundary (enter_cone + 5 deg): Conservative 29 / Normal 35 / Aggressive 41 deg
  static const double v[3] = { 0.8746, 0.8192, 0.7547 };
  return v[s_raise_sens];
}

static double wra_enter_cos(void) {
  // Full-vector Path A enter half-angle: Conservative 24 deg / Normal 30 deg / Aggressive 36 deg
  static const double v[3] = { 0.9135, 0.8660, 0.8090 };
  return v[s_raise_sens];
}

static double wra_exit_cos(void) {
  // Full-vector Path A exit/re-arm half-angle (+14..16 deg hysteresis): 38 / 45 / 52 deg
  static const double v[3] = { 0.7880, 0.7071, 0.6157 };
  return v[s_raise_sens];
}

static double wrb_raise_cos(void) {
  // v0.1.25 RTW amendment: raised Normal 24 -> 35 deg (equiv to RTW 600 mg in-bed chord)
  static const double v[3] = { 0.8192, 0.8192, 0.8480 }; // (B off) / 35 / 32 deg
  return v[s_raise_sens];
}

static int wrb_raise_deg_x10(void) {
  static const int v[3] = { 350, 350, 320 }; // (B off) / 35.0 / 32.0 deg
  return v[s_raise_sens];
}

static uint32_t wr_cooldown_ms(void) {
  static const uint32_t v[3] = { 3000, 3000, 1500 };  // 3s / 3s / 1.5s
  return v[s_raise_sens];
}

// ---- v0.1.18 Smart Raise Light diagnostics (+ v0.1.23 trigger/veto vector capture) ----
enum {
  DIAG_VETO_NONE         = 0,
  DIAG_VETO_DEAD         = 1,  // Path B Stage 3 160 ms dead-still slice (< 10 mg)
  DIAG_VETO_TIMEOUT      = 2,  // Path B Stage 2 plateau timeout
  DIAG_VETO_LOW_RMS      = 3,  // Path B Stage 3 whole-window RMS < 25 mg
  DIAG_VETO_TRANSIT      = 4,  // Path A delayed-confirmation cone exit (v0.1.25)
  DIAG_VETO_POSE         = 5,  // v0.1.32 P2': Path B end-pose outside VIEW_ZONE_B or > ceiling
  DIAG_VETO_REST         = 6,  // v0.1.32 P5: return-to-rest-anchor (Path A or B)
  DIAG_VETO_SLOW         = 7,  // v0.1.32 P1: half-asleep slow speed or bed-tier ext < 60 deg
  DIAG_VETO_CANCEL_DRIFT = 8,  // v0.1.32 telemetry: Path B Stage 2.5/3 drift > 10 deg cancel
  DIAG_VETO_CANCEL_TH    = 9,  // v0.1.32 telemetry: Path B Stage 3 theta < raise gate cancel
  DIAG_VETO_ST1_EXP      = 10, // v0.1.32 telemetry: Path B Stage 1 / S0-S2 expiration
  DIAG_VETO_COOLDOWN     = 11, // v0.1.32 telemetry: cooldown skip (Kimi #2 C5)
  DIAG_VETO_DROOP        = 12, // v0.1.33 A3: end theta dropped >= 10 deg below apex before fire (late droop)
  // v0.1.35 Path R (RTW rev 15) telemetry vetoes
  DIAG_VETO_RTW_TIMEOUT  = 13, // RTW_BLOCK_TIMEOUT: rotation exceeded 2000 ms
  DIAG_VETO_RTW_RESTING  = 14, // RTW_BLOCK_RESTING_HAND: lying box tremor RMS < 25 mg
  DIAG_VETO_RTW_DIR      = 15, // RTW_BLOCK_DIRECTION: toward_view gate failed
  DIAG_VETO_RTW_ROT      = 16, // RTW_BLOCK_ROTATION: insufficient chord rotation in view
  DIAG_VETO_RTW_VIEW     = 17, // RTW_BLOCK_VIEW: left viewing box during confirmation
  DIAG_VETO_RTW_MOTION   = 18, // RTW_BLOCK_MOTION: unsettled during confirmation
  DIAG_VETO_RTW_GRAVITY  = 19  // RTW_BLOCK_GRAVITY: invalid accel magnitude aborted attempt
};

typedef struct {
  uint32_t magic;
  int32_t today_a;        // today's lights via Path A
  int32_t today_b;        // today's lights via Path B
  int32_t today_day;      // epoch day of the today counters
  int32_t sleep_cur;      // lights during the ongoing Health sleep session
  int32_t sleep_last;     // lights during the last completed sleep session
  uint32_t pause_start;   // last deep-sleep pause begin (epoch)
  uint32_t pause_end;     // last deep-sleep pause end (epoch)
  uint32_t ev_time[8];    // ring, newest at (ev_head-1)
  uint8_t ev_path[8];     // 0=A, 1=B
  uint8_t ev_sens[8];     // sensitivity tier at the time
  uint8_t ev_head;        // next write index
  uint8_t ev_n;           // valid entries (<=8)
  uint8_t _pad_v1[2];     // matches v0.1.18..v0.1.22 trailing padding (v1 size = 84 bytes)
  // v0.1.23 appended vector capture fields (backward-compatible with v1 blob):
  uint8_t last_trig_valid;  // 0=none, 1=valid
  uint8_t last_trig_path;   // 0=A, 1=B
  int16_t last_trig_x;
  int16_t last_trig_y;
  int16_t last_trig_z;
  uint8_t last_veto_reason; // DIAG_VETO_*
  uint8_t _pad_v2;
  int16_t last_veto_x;
  int16_t last_veto_y;
  int16_t last_veto_z;
  // v0.1.24 appended max rotation angle for last Path B veto (v2 size = 100 bytes):
  uint8_t last_veto_deg;    // integer degrees 0..180 (Path B only; 0 for Path A / migrated)
  uint8_t _pad_v3[3];
  // v0.1.25 appended path for generalized A/B veto (v3 size = 104 bytes):
  uint8_t last_veto_path;   // 0=A, 1=B (old v2/v3 vetoes migrate to 1=B)
  uint8_t _pad_v4[3];
  // v0.1.26 appended epoch timestamp for last veto (v4 size = 108 bytes, total = 112 bytes):
  uint32_t last_veto_time;  // epoch seconds (0 = none / migrated from <=v0.1.25)
} DiagState;

#define DIAG_V1_SIZE offsetof(DiagState, last_trig_valid)
#define DIAG_V2_SIZE offsetof(DiagState, last_veto_deg)
#define DIAG_V3_SIZE offsetof(DiagState, last_veto_path)
#define DIAG_V4_SIZE offsetof(DiagState, last_veto_time)

static DiagState s_diag;
static bool s_diag_in_sleep = false;

// ---- v0.1.27 private diagnostic test-mode real-time upload (NEVER ship to store) ----
enum {
  DIAG_UP_TRIGGER    = 0,
  DIAG_UP_VETO       = 1,
  DIAG_UP_TAP_OK     = 2,
  DIAG_UP_TAP_REJECT = 3,
  DIAG_UP_REFILL     = 4,  // v0.1.32 telemetry: Path B resting anchor refill
  DIAG_UP_LOWER_OFF  = 5   // v0.1.35 RTW exp: controlled lower-off (light_enable(false))
};

enum {
  DIAG_TAP_REJ_WAVEFORM       = 1,
  DIAG_TAP_REJ_GUARDRAIL      = 2,
  DIAG_TAP_REJ_POSE           = 3,
  DIAG_TAP_REJ_GUARDRAIL_LONG = 4,  // v0.1.29: 1 s pre-onset cumulative rotation > 38 deg
  DIAG_TAP_REJ_GUARDRAIL_POST = 5   // v0.1.29: +100..+300 ms post-tap settling drift > 8 deg
};

typedef struct {
  uint32_t ts;
  uint8_t kind;   // DIAG_UP_*
  uint8_t path;   // 0=A, 1=B (trigger/veto)
  uint8_t arg;    // tier (trigger) / DIAG_VETO_* (veto) / DIAG_TAP_REJ_* (tap_reject)
  uint8_t deg;    // max rotation angle (veto / tap guardrail)
  int16_t x, y, z;
  // v0.1.30 Tier-1 Path A trigger telemetry (has_pa=1 only for Path A triggers)
  uint8_t has_pa;
  uint16_t pa_ems;
  uint8_t pa_re_drift;
  uint8_t pa_re_adev;
  uint8_t pa_re_both;
  uint8_t pa_hold_dip;
  uint8_t pa_gait_hold;
  uint8_t pa_early;
  uint8_t pa_conf;
  // v0.1.32 Path B anchor telemetry (has_pb=1 on Path B trigger/veto/refill)
  uint8_t has_pb;
  uint8_t pb_valid;
  int16_t pb_bx, pb_by, pb_bz;
  // v0.1.33 D5: Path B extended telemetry
  uint8_t pb_rate;        // peak 200 ms angular rate (deg/s equivalent, x10)
  uint8_t pb_sp200;       // min 200 ms theta span seen in stage 2 (x10)
  uint8_t pb_rest_n;      // rest anchor ring fill count
  uint8_t pb_near_d10;    // nearest rest-anchor distance (x10 deg, capped 180)
  uint8_t pb_ring_age[WRB_REST_ANCH_K];
  int16_t pb_ring_x[WRB_REST_ANCH_K];
  int16_t pb_ring_y[WRB_REST_ANCH_K];
  int16_t pb_ring_z[WRB_REST_ANCH_K];
  // v0.1.35 Path R (RTW rev 15) telemetry & lower_off age
  uint8_t has_pr;
  uint8_t pr_box;         // RtwBoxId (0=none, 1=upright, 2=lying)
  uint16_t pr_rot_mg;     // chord distance from resting reference (mg)
  uint16_t pr_box_dist;   // distance to active viewing box (mg)
  uint16_t pr_v2r_ms;     // view_to_raise_ms (trigger) or owned age_ms (lower_off)
  int16_t pr_rx, pr_ry, pr_rz;
} DiagUpItem;

typedef struct {
  uint8_t valid;
  uint8_t box;
  uint16_t rot_mg;
  uint16_t box_dist;
  uint16_t v2r_ms;
  int16_t rx, ry, rz;
} PathRDiagSnap;

typedef struct {
  uint8_t valid;
  uint8_t b_valid;
  int16_t bx, by, bz;
  // v0.1.33 D5 extended snapshot fields
  uint8_t rate;
  uint8_t sp200;
  uint8_t rest_n;
  uint8_t near_d10;
  uint8_t ring_age[WRB_REST_ANCH_K];
  int16_t ring_x[WRB_REST_ANCH_K];
  int16_t ring_y[WRB_REST_ANCH_K];
  int16_t ring_z[WRB_REST_ANCH_K];
} PathBDiagSnap;

typedef struct {
  uint8_t valid;
  uint16_t ems;
  uint8_t re_drift;
  uint8_t re_adev;
  uint8_t re_both;
  uint8_t hold_dip;
  uint8_t gait_hold;
  uint8_t early;
  uint8_t conf;
} PathADiagSnap;

#define DIAG_UP_Q_CAP         16
#define DIAG_UP_COALESCE_MS  500
#define DIAG_UP_RETRY_MS    2000
#define DIAG_UP_MAX_RETRIES    3

// v0.1.30 Tier-2 raw accel ring (2.5 s @ 50 Hz, int8 @ 16 mg/LSB, test mode only)
#define DIAG_RAW_LEN         125
#define DIAG_RAW_PRE_N        50
#define DIAG_RAW_POST_N       75
#define DIAG_RAW_SCALE_MG     16
#define DIAG_RAW_B64_LEN     500
#define DIAG_RAW_CHUNKS        3
#define DIAG_RAW_COOLDOWN_S    3

static bool s_diag_upload = false;
static uint32_t s_diag_session = 0;
static DiagUpItem s_up_q[DIAG_UP_Q_CAP];
static int s_up_head = 0;
static int s_up_count = 0;
static int s_up_inflight = 0;
static int s_up_retries = 0;
static bool s_outbox_busy = false;
static bool s_diag_reply_pending = false;
static AppTimer *s_up_timer = NULL;
static PathADiagSnap s_pa_trig_snap;
static PathBDiagSnap s_pb_diag_snap;
static PathRDiagSnap s_pr_diag_snap;

static int8_t s_raw_ring[DIAG_RAW_LEN * 3];
static int s_raw_ridx = 0;
static int s_raw_rn = 0;
static int s_raw_cap_rem = 0;
static uint32_t s_raw_cap_ts = 0;
static uint32_t s_raw_last_cap_ts = 0;
static uint16_t s_raw_seq = 0;
static char s_raw_b64[DIAG_RAW_B64_LEN + 1];
static uint8_t s_raw_tx_idx = 0;
static bool s_raw_tx_active = false;
static bool s_raw_inflight = false;

static void send_diag(void);
static void diag_upload_flush(void);

static void diag_raw_reset(void) {
  s_raw_ridx = 0;
  s_raw_rn = 0;
  s_raw_cap_rem = 0;
  s_raw_cap_ts = 0;
  s_raw_last_cap_ts = 0;
  s_raw_tx_idx = 0;
  s_raw_tx_active = false;
  s_raw_inflight = false;
}

static int8_t diag_raw_q8(int16_t v) {
  int q = (v >= 0) ? ((int)v + (DIAG_RAW_SCALE_MG / 2)) / DIAG_RAW_SCALE_MG
                   : ((int)v - (DIAG_RAW_SCALE_MG / 2)) / DIAG_RAW_SCALE_MG;
  if (q > 127) q = 127;
  if (q < -127) q = -127;
  return (int8_t)q;
}

static void diag_b64_encode(const uint8_t *in, int len, char *out) {
  static const char T[65] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  int o = 0;
  for (int i = 0; i < len; i += 3) {
    uint32_t b0 = in[i];
    uint32_t b1 = (i + 1 < len) ? in[i + 1] : 0;
    uint32_t b2 = (i + 2 < len) ? in[i + 2] : 0;
    uint32_t v = (b0 << 16) | (b1 << 8) | b2;
    out[o++] = T[(v >> 18) & 63];
    out[o++] = T[(v >> 12) & 63];
    out[o++] = (i + 1 < len) ? T[(v >> 6) & 63] : '=';
    out[o++] = (i + 2 < len) ? T[v & 63] : '=';
  }
  out[o] = '\0';
}

static void diag_up_schedule(uint32_t delay_ms);

static void diag_raw_push(int16_t x, int16_t y, int16_t z) {
  if (!s_diag_upload) return;
  int off = s_raw_ridx * 3;
  s_raw_ring[off]     = diag_raw_q8(x);
  s_raw_ring[off + 1] = diag_raw_q8(y);
  s_raw_ring[off + 2] = diag_raw_q8(z);
  s_raw_ridx = (s_raw_ridx + 1) % DIAG_RAW_LEN;
  if (s_raw_rn < DIAG_RAW_LEN) s_raw_rn++;
  if (s_raw_cap_rem > 0) {
    s_raw_cap_rem--;
    if (s_raw_cap_rem == 0 && !s_raw_tx_active) {
      uint8_t ordered[DIAG_RAW_LEN * 3];
      memset(ordered, 0, sizeof(ordered));
      int pad = DIAG_RAW_LEN - s_raw_rn;
      int start = (s_raw_ridx - s_raw_rn + DIAG_RAW_LEN) % DIAG_RAW_LEN;
      for (int k = 0; k < s_raw_rn; k++) {
        int src = ((start + k) % DIAG_RAW_LEN) * 3;
        int dst = (pad + k) * 3;
        ordered[dst]     = (uint8_t)s_raw_ring[src];
        ordered[dst + 1] = (uint8_t)s_raw_ring[src + 1];
        ordered[dst + 2] = (uint8_t)s_raw_ring[src + 2];
      }
      diag_b64_encode(ordered, DIAG_RAW_LEN * 3, s_raw_b64);
      s_raw_seq++;
      s_raw_tx_idx = 0;
      s_raw_tx_active = true;
      s_raw_inflight = false;
      APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG raw_ready seq=%u ts=%lu n=%d",
              (unsigned)s_raw_seq, (unsigned long)s_raw_cap_ts, s_raw_rn);
      diag_up_schedule(100);
    }
  }
}

static void diag_raw_trigger_capture(void) {
  if (!s_diag_upload) return;
  if (s_raw_cap_rem > 0 || s_raw_tx_active) return;
  uint32_t now = (uint32_t)time(NULL);
  if (s_raw_last_cap_ts != 0 && now >= s_raw_last_cap_ts &&
      (now - s_raw_last_cap_ts) < DIAG_RAW_COOLDOWN_S) {
    return;
  }
  s_raw_cap_rem = DIAG_RAW_POST_N;
  s_raw_cap_ts = now;
  s_raw_last_cap_ts = now;
}

static void diag_up_cancel_timer(void) {
  if (s_up_timer) {
    app_timer_cancel(s_up_timer);
    s_up_timer = NULL;
  }
}

static void diag_up_timer_cb(void *ctx) {
  (void)ctx;
  s_up_timer = NULL;
  diag_upload_flush();
}

static void diag_up_schedule(uint32_t delay_ms) {
  if (!s_diag_upload || (s_up_count <= 0 && !s_raw_tx_active)) return;
  if (s_up_timer) return;
  s_up_timer = app_timer_register(delay_ms, diag_up_timer_cb, NULL);
}

static char diag_path_char(uint8_t path) {
  if (path == 0) return 'A';
  if (path == 1) return 'B';
  return 'R';
}

static char rtw_box_char(uint8_t box_id) {
  if (box_id == RTW_BOX_UPRIGHT) return 'U';
  if (box_id == RTW_BOX_LYING) return 'L';
  return 'N';
}

static const char *diag_veto_reason_str(uint8_t reason) {
  switch (reason) {
    case DIAG_VETO_DEAD:         return "deadstill";
    case DIAG_VETO_TIMEOUT:      return "timeout";
    case DIAG_VETO_LOW_RMS:      return "lowrms";
    case DIAG_VETO_TRANSIT:      return "transit";
    case DIAG_VETO_POSE:         return "pose";
    case DIAG_VETO_REST:         return "rest_anchor";
    case DIAG_VETO_SLOW:         return "slow";
    case DIAG_VETO_CANCEL_DRIFT: return "cancel_drift";
    case DIAG_VETO_CANCEL_TH:    return "cancel_th";
    case DIAG_VETO_ST1_EXP:      return "st1_exp";
    case DIAG_VETO_COOLDOWN:     return "cooldown_skip";
    case DIAG_VETO_DROOP:        return "droop";
    case DIAG_VETO_RTW_TIMEOUT:  return "rtw_timeout";
    case DIAG_VETO_RTW_RESTING:  return "rtw_resting_hand";
    case DIAG_VETO_RTW_DIR:      return "rtw_direction";
    case DIAG_VETO_RTW_ROT:      return "rtw_rotation";
    case DIAG_VETO_RTW_VIEW:     return "rtw_outside_view";
    case DIAG_VETO_RTW_MOTION:   return "rtw_unsettled";
    case DIAG_VETO_RTW_GRAVITY:  return "rtw_gravity";
    default:                     return "unknown";
  }
}

static const char *diag_tap_rej_str(uint8_t reason) {
  switch (reason) {
    case DIAG_TAP_REJ_WAVEFORM:       return "waveform";
    case DIAG_TAP_REJ_GUARDRAIL:      return "guardrail";
    case DIAG_TAP_REJ_POSE:           return "pose";
    case DIAG_TAP_REJ_GUARDRAIL_LONG: return "guardrail_long";
    case DIAG_TAP_REJ_GUARDRAIL_POST: return "guardrail_post";
    default:                          return "unknown";
  }
}

static void diag_upload_enqueue(uint8_t kind, uint8_t path, uint8_t arg,
                                uint8_t deg, int16_t x, int16_t y, int16_t z) {
  if (!s_diag_upload) return;
  if (s_up_count >= DIAG_UP_Q_CAP) {
    // Drop oldest (unless currently in-flight; if head is in-flight, drop just after in-flight)
    if (s_up_inflight == 0) {
      s_up_head = (s_up_head + 1) % DIAG_UP_Q_CAP;
      s_up_count--;
    } else {
      return;
    }
  }
  int tail = (s_up_head + s_up_count) % DIAG_UP_Q_CAP;
  s_up_q[tail].ts = (uint32_t)time(NULL);
  s_up_q[tail].kind = kind;
  s_up_q[tail].path = path;
  s_up_q[tail].arg = arg;
  s_up_q[tail].deg = deg;
  s_up_q[tail].x = x;
  s_up_q[tail].y = y;
  s_up_q[tail].z = z;
  if (kind == DIAG_UP_TRIGGER && path == 0 && s_pa_trig_snap.valid) {
    s_up_q[tail].has_pa = 1;
    s_up_q[tail].pa_ems = s_pa_trig_snap.ems;
    s_up_q[tail].pa_re_drift = s_pa_trig_snap.re_drift;
    s_up_q[tail].pa_re_adev = s_pa_trig_snap.re_adev;
    s_up_q[tail].pa_re_both = s_pa_trig_snap.re_both;
    s_up_q[tail].pa_hold_dip = s_pa_trig_snap.hold_dip;
    s_up_q[tail].pa_gait_hold = s_pa_trig_snap.gait_hold;
    s_up_q[tail].pa_early = s_pa_trig_snap.early;
    s_up_q[tail].pa_conf = s_pa_trig_snap.conf;
    s_pa_trig_snap.valid = 0;
  } else {
    s_up_q[tail].has_pa = 0;
  }
  if ((kind == DIAG_UP_REFILL || ((kind == DIAG_UP_TRIGGER || kind == DIAG_UP_VETO) && path == 1)) &&
      s_pb_diag_snap.valid) {
    s_up_q[tail].has_pb = 1;
    s_up_q[tail].pb_valid = s_pb_diag_snap.b_valid;
    s_up_q[tail].pb_bx = s_pb_diag_snap.bx;
    s_up_q[tail].pb_by = s_pb_diag_snap.by;
    s_up_q[tail].pb_bz = s_pb_diag_snap.bz;
    s_up_q[tail].pb_rate = s_pb_diag_snap.rate;
    s_up_q[tail].pb_sp200 = s_pb_diag_snap.sp200;
    s_up_q[tail].pb_rest_n = s_pb_diag_snap.rest_n;
    s_up_q[tail].pb_near_d10 = s_pb_diag_snap.near_d10;
    for (int k = 0; k < WRB_REST_ANCH_K; k++) {
      s_up_q[tail].pb_ring_x[k] = s_pb_diag_snap.ring_x[k];
      s_up_q[tail].pb_ring_y[k] = s_pb_diag_snap.ring_y[k];
      s_up_q[tail].pb_ring_z[k] = s_pb_diag_snap.ring_z[k];
      s_up_q[tail].pb_ring_age[k] = s_pb_diag_snap.ring_age[k];
    }
  } else {
    s_up_q[tail].has_pb = 0;
  }
  if ((kind == DIAG_UP_LOWER_OFF || ((kind == DIAG_UP_TRIGGER || kind == DIAG_UP_VETO) && path == 2)) &&
      s_pr_diag_snap.valid) {
    s_up_q[tail].has_pr = 1;
    s_up_q[tail].pr_box = s_pr_diag_snap.box;
    s_up_q[tail].pr_rot_mg = s_pr_diag_snap.rot_mg;
    s_up_q[tail].pr_box_dist = s_pr_diag_snap.box_dist;
    s_up_q[tail].pr_v2r_ms = s_pr_diag_snap.v2r_ms;
    s_up_q[tail].pr_rx = s_pr_diag_snap.rx;
    s_up_q[tail].pr_ry = s_pr_diag_snap.ry;
    s_up_q[tail].pr_rz = s_pr_diag_snap.rz;
    s_pr_diag_snap.valid = 0;
  } else {
    s_up_q[tail].has_pr = 0;
  }
  s_up_count++;
  s_up_retries = 0;
  diag_up_schedule(DIAG_UP_COALESCE_MS);
}

static void diag_upload_flush(void) {
  if (!s_diag_upload || (s_up_count <= 0 && !s_raw_tx_active)) return;
  if (s_outbox_busy) {
    diag_up_schedule(DIAG_UP_COALESCE_MS);
    return;
  }
  if (s_up_count <= 0 && s_raw_tx_active) {
    static const int c_off[DIAG_RAW_CHUNKS] = { 0, 172, 344 };
    static const int c_len[DIAG_RAW_CHUNKS] = { 172, 172, 156 };
    if (s_raw_tx_idx >= DIAG_RAW_CHUNKS) {
      s_raw_tx_active = false;
      return;
    }
    char buf[240];
    int idx = (int)s_raw_tx_idx;
    int off = snprintf(buf, sizeof(buf), "%lu|W,%lu,%u,%d,%d,",
                       (unsigned long)s_diag_session, (unsigned long)s_raw_cap_ts,
                       (unsigned)s_raw_seq, idx, DIAG_RAW_CHUNKS);
    int slen = c_len[idx];
    if (off > 0 && off + slen + 2 < (int)sizeof(buf)) {
      memcpy(buf + off, s_raw_b64 + c_off[idx], (size_t)slen);
      off += slen;
      buf[off++] = ';';
      buf[off] = '\0';
    } else {
      s_raw_tx_active = false;
      return;
    }
    DictionaryIterator *iter;
    AppMessageResult r = app_message_outbox_begin(&iter);
    if (r != APP_MSG_OK) {
      if (s_up_retries < DIAG_UP_MAX_RETRIES) {
        s_up_retries++;
        diag_up_schedule(DIAG_UP_RETRY_MS);
      } else {
        s_raw_tx_active = false;
      }
      return;
    }
    dict_write_cstring(iter, MESSAGE_KEY_DiagEvent, buf);
    s_outbox_busy = true;
    s_raw_inflight = true;
    r = app_message_outbox_send();
    if (r != APP_MSG_OK) {
      s_outbox_busy = false;
      s_raw_inflight = false;
      if (s_up_retries < DIAG_UP_MAX_RETRIES) {
        s_up_retries++;
        diag_up_schedule(DIAG_UP_RETRY_MS);
      } else {
        s_raw_tx_active = false;
      }
    } else {
      APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG raw_tx seq=%u chunk=%d/%d len=%d",
              (unsigned)s_raw_seq, idx + 1, DIAG_RAW_CHUNKS, off);
    }
    return;
  }
  char buf[280];
  int off = snprintf(buf, sizeof(buf), "%lu|", (unsigned long)s_diag_session);
  int sent_n = 0;
  for (int i = 0; i < s_up_count; i++) {
    const DiagUpItem *it = &s_up_q[(s_up_head + i) % DIAG_UP_Q_CAP];
    char rec[160];
    int rlen = 0;
    if (it->kind == DIAG_UP_TRIGGER) {
      if (it->path == 0 && it->has_pa) {
        rlen = snprintf(rec, sizeof(rec), "T,%lu,A,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u,%u;",
                        (unsigned long)it->ts, (int)it->arg,
                        (int)it->x, (int)it->y, (int)it->z,
                        (unsigned)it->pa_ems, (unsigned)it->pa_re_drift,
                        (unsigned)it->pa_re_adev, (unsigned)it->pa_re_both,
                        (unsigned)it->pa_hold_dip, (unsigned)it->pa_gait_hold,
                        (unsigned)it->pa_early, (unsigned)it->pa_conf);
      } else if (it->path == 1 && it->has_pb) {
        rlen = snprintf(rec, sizeof(rec), "T,%lu,B,%d,%d,%d,%d,%u,%d,%d,%d,%u,%u,%u,%u;",
                        (unsigned long)it->ts, (int)it->arg,
                        (int)it->x, (int)it->y, (int)it->z,
                        (unsigned)it->pb_valid,
                        (int)it->pb_bx, (int)it->pb_by, (int)it->pb_bz,
                        (unsigned)it->pb_rate, (unsigned)it->pb_sp200,
                        (unsigned)it->pb_rest_n, (unsigned)it->pb_near_d10);
      } else if (it->path == 2 && it->has_pr) {
        rlen = snprintf(rec, sizeof(rec), "T,%lu,R,%d,%d,%d,%d,%c,%u,%u,%u,%d,%d,%d;",
                        (unsigned long)it->ts, (int)it->arg,
                        (int)it->x, (int)it->y, (int)it->z,
                        rtw_box_char(it->pr_box),
                        (unsigned)it->pr_rot_mg, (unsigned)it->pr_box_dist,
                        (unsigned)it->pr_v2r_ms,
                        (int)it->pr_rx, (int)it->pr_ry, (int)it->pr_rz);
      } else {
        rlen = snprintf(rec, sizeof(rec), "T,%lu,%c,%d,%d,%d,%d;",
                        (unsigned long)it->ts, diag_path_char(it->path),
                        (int)it->arg, (int)it->x, (int)it->y, (int)it->z);
      }
    } else if (it->kind == DIAG_UP_VETO) {
      if (it->path == 1 && it->has_pb) {
        rlen = snprintf(rec, sizeof(rec), "V,%lu,B,%s,%d,%d,%d,%d,%u,%d,%d,%d,%u,%u,%u,%u;",
                        (unsigned long)it->ts, diag_veto_reason_str(it->arg),
                        (int)it->deg, (int)it->x, (int)it->y, (int)it->z,
                        (unsigned)it->pb_valid,
                        (int)it->pb_bx, (int)it->pb_by, (int)it->pb_bz,
                        (unsigned)it->pb_rate, (unsigned)it->pb_sp200,
                        (unsigned)it->pb_rest_n, (unsigned)it->pb_near_d10);
      } else if (it->path == 2 && it->has_pr) {
        rlen = snprintf(rec, sizeof(rec), "V,%lu,R,%s,%d,%d,%d,%d,%c,%u,%u,%d,%d,%d;",
                        (unsigned long)it->ts, diag_veto_reason_str(it->arg),
                        (int)it->deg, (int)it->x, (int)it->y, (int)it->z,
                        rtw_box_char(it->pr_box),
                        (unsigned)it->pr_rot_mg, (unsigned)it->pr_box_dist,
                        (int)it->pr_rx, (int)it->pr_ry, (int)it->pr_rz);
      } else {
        rlen = snprintf(rec, sizeof(rec), "V,%lu,%c,%s,%d,%d,%d,%d;",
                        (unsigned long)it->ts, diag_path_char(it->path),
                        diag_veto_reason_str(it->arg), (int)it->deg,
                        (int)it->x, (int)it->y, (int)it->z);
      }
    } else if (it->kind == DIAG_UP_LOWER_OFF) {
      rlen = snprintf(rec, sizeof(rec), "L,%lu,%c,%u,%d,%d,%d;",
                      (unsigned long)it->ts, diag_path_char(it->path),
                      (unsigned)(it->has_pr ? it->pr_v2r_ms : 0U),
                      (int)it->x, (int)it->y, (int)it->z);
    } else if (it->kind == DIAG_UP_REFILL) {
      // v0.1.33 D5: refill records carry the whole rest-anchor ring (vector + age seconds)
      rlen = snprintf(rec, sizeof(rec), "F,%lu,%u,%d,%d,%d,%u",
                      (unsigned long)it->ts, (unsigned)it->pb_valid,
                      (int)it->x, (int)it->y, (int)it->z,
                      (unsigned)(it->has_pb ? it->pb_rest_n : 0));
      if (it->has_pb) {
        for (int k = 0; k < it->pb_rest_n && k < WRB_REST_ANCH_K; k++) {
          rlen += snprintf(rec + rlen, sizeof(rec) - (size_t)rlen, ",%d,%d,%d,%u",
                           (int)it->pb_ring_x[k], (int)it->pb_ring_y[k],
                           (int)it->pb_ring_z[k], (unsigned)it->pb_ring_age[k]);
        }
      }
      rlen += snprintf(rec + rlen, sizeof(rec) - (size_t)rlen, ";");
    } else if (it->kind == DIAG_UP_TAP_OK) {
      rlen = snprintf(rec, sizeof(rec), "K,%lu;", (unsigned long)it->ts);
    } else if (it->deg > 0) {
      rlen = snprintf(rec, sizeof(rec), "R,%lu,%s,%d;",
                      (unsigned long)it->ts, diag_tap_rej_str(it->arg), (int)it->deg);
    } else {
      rlen = snprintf(rec, sizeof(rec), "R,%lu,%s;",
                      (unsigned long)it->ts, diag_tap_rej_str(it->arg));
    }
    if (rlen <= 0 || off + rlen >= (int)sizeof(buf) - 1) {
      break;
    }
    memcpy(buf + off, rec, (size_t)rlen);
    off += rlen;
    buf[off] = '\0';
    sent_n++;
  }
  if (sent_n <= 0) return;

  DictionaryIterator *iter;
  AppMessageResult r = app_message_outbox_begin(&iter);
  if (r != APP_MSG_OK) {
    if (s_up_retries < DIAG_UP_MAX_RETRIES) {
      s_up_retries++;
      diag_up_schedule(DIAG_UP_RETRY_MS);
    }
    return;
  }
  dict_write_cstring(iter, MESSAGE_KEY_DiagEvent, buf);
  s_outbox_busy = true;
  s_up_inflight = sent_n;
  r = app_message_outbox_send();
  if (r != APP_MSG_OK) {
    s_outbox_busy = false;
    s_up_inflight = 0;
    if (s_up_retries < DIAG_UP_MAX_RETRIES) {
      s_up_retries++;
      diag_up_schedule(DIAG_UP_RETRY_MS);
    }
  } else {
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG upload_tx n=%d len=%d sess=%lu",
            sent_n, off, (unsigned long)s_diag_session);
  }
}

static void out_sent(DictionaryIterator *iter, void *ctx) {
  (void)iter; (void)ctx;
  s_outbox_busy = false;
  if (s_raw_inflight) {
    s_raw_inflight = false;
    s_up_retries = 0;
    s_raw_tx_idx++;
    if (s_raw_tx_idx >= DIAG_RAW_CHUNKS) {
      s_raw_tx_active = false;
    }
  } else if (s_up_inflight > 0) {
    s_up_head = (s_up_head + s_up_inflight) % DIAG_UP_Q_CAP;
    s_up_count -= s_up_inflight;
    if (s_up_count < 0) s_up_count = 0;
    s_up_inflight = 0;
    s_up_retries = 0;
  }
  if (s_diag_reply_pending) {
    s_diag_reply_pending = false;
    send_diag();
    return;
  }
  if (s_diag_upload && (s_up_count > 0 || s_raw_tx_active)) {
    diag_up_schedule(100);
  }
}

static void out_failed(DictionaryIterator *iter, AppMessageResult reason, void *ctx) {
  (void)iter; (void)reason; (void)ctx;
  s_outbox_busy = false;
  if (s_raw_inflight) {
    s_raw_inflight = false;
    if (s_diag_upload && s_raw_tx_active && s_up_retries < DIAG_UP_MAX_RETRIES) {
      s_up_retries++;
      diag_up_schedule(DIAG_UP_RETRY_MS);
    } else {
      s_raw_tx_active = false;
    }
  } else if (s_up_inflight > 0) {
    s_up_inflight = 0;
    if (s_diag_upload && s_up_count > 0 && s_up_retries < DIAG_UP_MAX_RETRIES) {
      s_up_retries++;
      diag_up_schedule(DIAG_UP_RETRY_MS);
    }
  }
  if (s_diag_reply_pending) {
    s_diag_reply_pending = false;
    send_diag();
  }
}

static void diag_save(void) {
  persist_write_data(PERSIST_DIAG, &s_diag, sizeof(s_diag));
}

static void diag_clear(void) {
  memset(&s_diag, 0, sizeof(s_diag));
  s_diag.magic = DIAG_MAGIC;
  diag_save();
  APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG clear");
}

static void diag_load(void) {
  memset(&s_diag, 0, sizeof(s_diag));
  int n = persist_read_data(PERSIST_DIAG, &s_diag, sizeof(s_diag));
  if (n == (int)sizeof(s_diag) && s_diag.magic == DIAG_MAGIC) {
    return;
  }
  if (n >= (int)DIAG_V4_SIZE && n < (int)sizeof(s_diag) && s_diag.magic == DIAG_MAGIC) {
    // Seamless upgrade from v0.1.25 blob: preserve all fields, timestamp=0 (unrecorded)
    s_diag.last_veto_time = 0;
    diag_save();
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG migrated_v4 bytes=%d->%d", n, (int)sizeof(s_diag));
    return;
  }
  if (n >= (int)DIAG_V3_SIZE && n < (int)DIAG_V4_SIZE && s_diag.magic == DIAG_MAGIC) {
    // Seamless upgrade from v0.1.24 blob: all prior vetoes were Path B
    s_diag.last_veto_path = (s_diag.last_veto_reason != DIAG_VETO_NONE) ? 1 : 0;
    s_diag.last_veto_time = 0;
    diag_save();
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG migrated_v3 bytes=%d->%d", n, (int)sizeof(s_diag));
    return;
  }
  if (n >= (int)DIAG_V2_SIZE && n < (int)DIAG_V3_SIZE && s_diag.magic == DIAG_MAGIC) {
    // Seamless upgrade from v0.1.23 blob: preserve counters, ring, and v2 vectors (prior vetoes = Path B)
    s_diag.last_veto_deg = 0;
    s_diag.last_veto_path = (s_diag.last_veto_reason != DIAG_VETO_NONE) ? 1 : 0;
    diag_save();
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG migrated_v2 bytes=%d->%d", n, (int)sizeof(s_diag));
    return;
  }
  if (n >= (int)DIAG_V1_SIZE && n < (int)DIAG_V2_SIZE && s_diag.magic == DIAG_MAGIC) {
    // Seamless upgrade from v0.1.18..v0.1.22 blob: preserve all existing counters/ring
    s_diag.last_trig_valid = 0;
    s_diag.last_trig_path = 0;
    s_diag.last_trig_x = 0; s_diag.last_trig_y = 0; s_diag.last_trig_z = 0;
    s_diag.last_veto_reason = DIAG_VETO_NONE;
    s_diag.last_veto_x = 0; s_diag.last_veto_y = 0; s_diag.last_veto_z = 0;
    s_diag.last_veto_deg = 0;
    s_diag.last_veto_path = 0;
    diag_save();
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG migrated_v1 bytes=%d->%d", n, (int)sizeof(s_diag));
    return;
  }
  memset(&s_diag, 0, sizeof(s_diag));
  s_diag.magic = DIAG_MAGIC;
}

// Called ONLY where light_enable_interaction() actually fires. path: 0=A, 1=B.
static void diag_record_light(int path, int16_t x, int16_t y, int16_t z) {
  time_t now = time(NULL);
  int32_t day = (int32_t)(now / 86400);
  if (day != s_diag.today_day) {
    s_diag.today_day = day;
    s_diag.today_a = 0;
    s_diag.today_b = 0;
  }
  if (path == 0) s_diag.today_a++; else s_diag.today_b++;
  if (s_diag_in_sleep) s_diag.sleep_cur++;
  int i = s_diag.ev_head;
  s_diag.ev_time[i] = (uint32_t)now;
  s_diag.ev_path[i] = (uint8_t)path;
  s_diag.ev_sens[i] = (uint8_t)s_raise_sens;
  s_diag.ev_head = (uint8_t)((i + 1) % 8);
  if (s_diag.ev_n < 8) s_diag.ev_n++;
  s_diag.last_trig_valid = 1;
  s_diag.last_trig_path = (uint8_t)path;
  s_diag.last_trig_x = x;
  s_diag.last_trig_y = y;
  s_diag.last_trig_z = z;
  diag_save();
  diag_upload_enqueue(DIAG_UP_TRIGGER, (uint8_t)path, (uint8_t)s_raise_sens, 0, x, y, z);
}

static void diag_record_veto(uint8_t path, uint8_t reason,
                             int16_t x, int16_t y, int16_t z, int max_deg) {
  if (max_deg < 0) max_deg = 0;
  if (max_deg > 180) max_deg = 180;
  s_diag.last_veto_path = path;
  s_diag.last_veto_reason = reason;
  s_diag.last_veto_x = x;
  s_diag.last_veto_y = y;
  s_diag.last_veto_z = z;
  s_diag.last_veto_deg = (uint8_t)max_deg;
  s_diag.last_veto_time = (uint32_t)time(NULL);
  diag_save();
  diag_upload_enqueue(DIAG_UP_VETO, path, reason, (uint8_t)max_deg, x, y, z);
}

// Reply to a diagnostics request from the settings page: counters + pause
// window + last-8 ring + last trigger/veto vectors.
static void send_diag(void) {
  time_t now = time(NULL);
  int32_t day = (int32_t)(now / 86400);
  int32_t ta = (day == s_diag.today_day) ? s_diag.today_a : 0;
  int32_t tb = (day == s_diag.today_day) ? s_diag.today_b : 0;
  char ev[180];
  int off = 0;
  ev[0] = '\0';
  int n = s_diag.ev_n;
  for (int k = 0; k < n && off < (int)sizeof(ev) - 24; k++) {
    int idx = (s_diag.ev_head - 1 - k + 16) % 8;
    time_t t = (time_t)s_diag.ev_time[idx];
    struct tm *tmv = localtime(&t);
    off += snprintf(ev + off, sizeof(ev) - off, "%02d-%02d %02d:%02d:%02d,%d,%d;",
                    tmv->tm_mon + 1, tmv->tm_mday, tmv->tm_hour, tmv->tm_min, tmv->tm_sec,
                    (int)s_diag.ev_path[idx], (int)s_diag.ev_sens[idx]);
  }
  char trig_s[32];
  if (s_diag.last_trig_valid) {
    snprintf(trig_s, sizeof(trig_s), "%d,%d,%d,%d",
             (int)s_diag.last_trig_path,
             (int)s_diag.last_trig_x, (int)s_diag.last_trig_y, (int)s_diag.last_trig_z);
  } else {
    trig_s[0] = '\0';
  }
  char veto_s[32];
  if (s_diag.last_veto_reason != DIAG_VETO_NONE) {
    snprintf(veto_s, sizeof(veto_s), "%d,%d,%d,%d",
             (int)s_diag.last_veto_reason,
             (int)s_diag.last_veto_x, (int)s_diag.last_veto_y, (int)s_diag.last_veto_z);
  } else {
    veto_s[0] = '\0';
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG send a=%d b=%d sleep=%d p0=%lu p1=%lu n=%d ev=%s",
          (int)ta, (int)tb, (int)s_diag.sleep_last,
          (unsigned long)s_diag.pause_start, (unsigned long)s_diag.pause_end, n, ev);
  APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG vec trig=%s veto=%s vpath=%d deg=%d vt=%lu",
          trig_s, veto_s, (int)s_diag.last_veto_path, (int)s_diag.last_veto_deg,
          (unsigned long)s_diag.last_veto_time);
  if (s_outbox_busy) {
    s_diag_reply_pending = true;
    return;
  }
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_int32(iter, MESSAGE_KEY_DiagTodayA, ta);
    dict_write_int32(iter, MESSAGE_KEY_DiagTodayB, tb);
    dict_write_int32(iter, MESSAGE_KEY_DiagSleepLast, s_diag.sleep_last);
    dict_write_uint32(iter, MESSAGE_KEY_DiagPauseStart, s_diag.pause_start);
    dict_write_uint32(iter, MESSAGE_KEY_DiagPauseEnd, s_diag.pause_end);
    dict_write_cstring(iter, MESSAGE_KEY_DiagEvents, ev);
    dict_write_cstring(iter, MESSAGE_KEY_DiagLastTrig, trig_s);
    dict_write_cstring(iter, MESSAGE_KEY_DiagLastVeto, veto_s);
    dict_write_int32(iter, MESSAGE_KEY_DiagLastVetoDeg, (int32_t)s_diag.last_veto_deg);
    dict_write_int32(iter, MESSAGE_KEY_DiagLastVetoPath, (int32_t)s_diag.last_veto_path);
    dict_write_uint32(iter, MESSAGE_KEY_DiagLastVetoTime, s_diag.last_veto_time);
    s_outbox_busy = true;
    if (app_message_outbox_send() != APP_MSG_OK) {
      s_outbox_busy = false;
    }
  }
}

static Window *s_win;
static Window *s_detail_win;
static Layer *s_scene;
static Layer *s_detail_layer;
static int s_phase_ticks = 0;                       // 0 = canonical static frame 0; +1 per 250 ms tick (0.25 s)

// Gaze-driven animation state (zero timers run when frozen!)
static AppTimer *s_anim_timer = NULL;
static AppTimer *s_away_timer = NULL;
static AppTimer *s_interact_timer = NULL;
static AppTimer *s_deadline_timer = NULL;
static uint64_t s_play_deadline_ms = 0;
static bool s_anim_playing = false;
static bool s_gaze_viewing = false;
static bool s_interact_active = false;
static int s_gaze_view_cnt = 0;
static int s_gaze_away_cnt = 0;

// Viewing-pose tracking for Defense 3 (tap pose gate) & Defense 4 (detail auto-exit):
// reuses s_gaze_viewing (Path A hysteresis) + s_b_viewing (Path B lying-down raise)
// + Path R unified RTW_VIEWING (Normal/Aggressive only).
static bool s_b_viewing = false;
static int32_t s_b_vx = 0, s_b_vy = 0, s_b_vz = 0;
static int s_b_away_cnt = 0;
static uint64_t s_last_view_ms = 0;
static uint64_t s_last_sample_ms = 0;
static AppTimer *s_detail_exit_timer = NULL;
static bool s_auto_exiting_detail = false;

// Path R (RTW rev 15) + unified VIEWING latch + controlled lower-off state (Normal/Aggressive only)
#define LOWER_OFF_INTERACT_GUARD_MS 2000ULL
static RtwDetector s_rtw;
static uint64_t s_rtw_clock_ms = 0;
static uint8_t s_rtw_decim = 0;
static uint64_t s_rtw_last_veto_ms = 0;
static bool s_rtw_attempt_vetoed = false;
static bool s_light_owned = false;
static uint64_t s_light_owned_ms = 0;
static uint8_t s_light_owned_path = 0;
static bool s_has_interact = false;
static uint64_t s_last_interact_ms = 0;

static double anim_phase_sec(void) {
  return (double)s_phase_ticks * 0.25;
}

static int round_i(double v) {
  return (v >= 0.0) ? (int)(v + 0.5) : (int)(v - 0.5);
}

// Always-on 50 Hz bezel-tap + gaze + smart-raise detector state
static bool s_accel_has_prev = false;
static bool s_accel_has_prev2 = false;
static int16_t s_prev_x = 0, s_prev_y = 0, s_prev_z = 0;
static int16_t s_prev2_x = 0, s_prev2_y = 0, s_prev2_z = 0;
static uint64_t s_last_toggle_ms = 0;

// 50 Hz bezel-tap waveform discriminator + +/-300 ms wrist-raise guardrail state
typedef struct {
  bool active;
  bool from_hw_tap;
  bool short_passed;                     // passed +100 ms waveform check, verifying +300 ms guardrail
  uint64_t onset_ms;                     // tap onset timestamp in sample_ms domain (for Defense 3 grace window)
  int32_t guard_pre300_x, guard_pre300_y, guard_pre300_z; // -320..-280 ms pre-guardrail gravity
  int32_t guard_pre180_x, guard_pre180_y, guard_pre180_z; // -200..-160 ms mid pre-guardrail gravity
  int32_t pre_ax, pre_ay, pre_az;        // pre-event anchor gravity (-160..-120 ms)
  int32_t base_x, base_y, base_z;        // pre-onset baseline (-40..-20 ms)
  int samples_seen;                      // 1..BEZEL_GUARD_POST_SAMPLES (+20..+300 ms)
  int active_width;                      // count of samples displaced from baseline (+20..+100 ms)
  int32_t impulse_sum;                   // 2-sample onset L1 sum from baseline (v0.1.27)
  int pre_max_jerk;                      // max L1 jerk in -200..-40 ms before tap onset (v0.1.27)
  int long_rot_deg;                      // 1 s pre-onset cumulative smoothed rotation in deg (v0.1.29)
  int tail_max_jerk;                     // max L1 jerk in settled tail (+80..+240 ms)
  int32_t post_sx, post_sy, post_sz;     // +60..+100 ms gravity sum
  int post_cnt;
  int32_t post100_x, post100_y, post100_z;
  int32_t gpost_sx, gpost_sy, gpost_sz;  // +260..+300 ms post-guardrail gravity sum
  int gpost_cnt;
} BezelCandidate;

static int16_t s_bh_x[BEZEL_HIST_LEN];
static int16_t s_bh_y[BEZEL_HIST_LEN];
static int16_t s_bh_z[BEZEL_HIST_LEN];
static int s_bh_head = 0;
static int s_bh_count = 0;
static BezelCandidate s_bezel_cand;

// Dual-path Smart Raise Light state (ported verbatim from Suunto Core Like v0.9.28)
// Path A: absolute pose machine
static bool s_pa_armed = false;
static int s_pa_settle = 0;
static int s_pa_confirm = 0;                              // v0.1.25/26/28 confirmation counter (0=off)
static int s_pa_conf_grace = 0;                           // v0.1.28 brief rim-bounce grace counter
static int16_t s_pa_rx = 0, s_pa_ry = 0, s_pa_rz = 0;
static uint64_t s_pa_anchor_ms = 0;
static bool s_pa_in_cone = false;
static uint64_t s_pa_entry_ms = 0;
static bool s_pa_has_ema = false;
static double s_pa_ex = 0.0, s_pa_ey = 0.0, s_pa_ez = 0.0;
static int16_t s_pa_ring_x[WRA_SETTLED_RING];
static int16_t s_pa_ring_y[WRA_SETTLED_RING];
static int16_t s_pa_ring_z[WRA_SETTLED_RING];
static int s_pa_ring_idx = 0;
static int s_pa_ring_n = 0;
// v0.1.30 PROP_1_POST_MEAN post-entry gait hold buffer + dip grace + Tier-1 attempt counters
static int16_t s_pa_post_x[WRA_GAIT_HOLD_MIN_N];
static int16_t s_pa_post_y[WRA_GAIT_HOLD_MIN_N];
static int16_t s_pa_post_z[WRA_GAIT_HOLD_MIN_N];
static int s_pa_post_idx = 0;
static int s_pa_post_n = 0;
static int s_pa_hold_dip = 0;
static uint32_t s_pa_ticks = 0;
static uint32_t s_pa_first_entry_tick = 0;
static bool s_pa_has_first_entry = false;
static uint8_t s_pa_re_drift = 0;
static uint8_t s_pa_re_adev = 0;
static uint8_t s_pa_re_both = 0;
static uint8_t s_pa_hold_dip_tot = 0;
static uint8_t s_pa_gait_hold_hit = 0;
// Path B: relative rotation vs a still-window-refreshed resting baseline + 3-stage confirmation (v0.1.21/0.1.22)
enum {
  RB_STAGE_IDLE     = 0,
  RB_STAGE_ROTATE   = 1,  // Stage 1: waiting for >= 35/32 deg within 2 s (v0.1.25 RTW)
  RB_STAGE_WAIT_END = 2,  // Stage 2: waiting for EMA angle plateau (200 ms < 2.5 deg, max 900 ms)
  RB_STAGE_DELAY    = 3,  // Stage 2.5: 0.20 s post-plateau gap (>10 deg drift cancels; v0.1.25 RTW)
  RB_STAGE_CONFIRM  = 4   // Stage 3: 0.40 s RTW confirm (per-tick pose, skip 3 samples RMS, dead-still veto)
};
static bool s_rb_valid = false;
static int32_t s_rb_bx = 0, s_rb_by = 0, s_rb_bz = 0;
static int s_rb_still = 0;
static int16_t s_rb_wx = 0, s_rb_wy = 0, s_rb_wz = 0;   // still-window anchor
static int s_rb_stage = RB_STAGE_IDLE;
static uint64_t s_rb_start_ms = 0;
static int s_rb_wait_n = 0;
static double s_rb_ex = 0.0, s_rb_ey = 0.0, s_rb_ez = 0.0; // Stage 2+ EMA smoothed vector
static double s_rb_px = 0.0, s_rb_py = 0.0, s_rb_pz = 0.0; // Stage 2.5 plateau reference vector
static int s_rb_delay_n = 0;
static int16_t s_rb_theta_x10[WRB_PLATEAU_SAMPLES];        // Stage 2 200 ms theta ring (0.1 deg)
static int s_rb_plat_idx = 0;
static int s_rb_plat_n = 0;
static int s_rb_max_deg_x10 = 0;                           // max rotation angle in this Path B attempt
static uint64_t s_rb_motion_end_ms = 0;
static int32_t s_rb_conf_d2[WRB_CONFIRM_SAMPLES];
static int s_rb_conf_n = 0;
static int64_t s_rb_conf_sumsq = 0;
// v0.1.32 Path B P0/P1/P2'/P5/M2/S0 state
static int16_t s_rb_rate_hist[WRB_RATE_HIST_N];
static int s_rb_rate_n = 0;
static int s_rb_peak_rate_x10 = 0;
static int s_rb_prog_max_x10 = 0;
static int s_rb_prog_n = 0;
static int s_rb_tot_n = 0;
static bool s_rb_was_extended = false;
static int s_rb_min_span_x10 = 0;                            // v0.1.33 D5: min 200 ms span in stage 2
static uint64_t s_rb_cur_ms = 0;                             // v0.1.33 D5: current sample clock for ring ages
static bool s_rb_post_fire_hold = false;
static int s_rb_post_fire_away = 0;
static bool s_rb_has_last_trig = false;
static int16_t s_rb_last_tx = 0, s_rb_last_ty = 0, s_rb_last_tz = 0;
static int16_t s_rb_rest_x[WRB_REST_ANCH_K];
static int16_t s_rb_rest_y[WRB_REST_ANCH_K];
static int16_t s_rb_rest_z[WRB_REST_ANCH_K];
static uint64_t s_rb_rest_ms[WRB_REST_ANCH_K];             // v0.1.33 D5: per-anchor timestamp for ring age telemetry
static int16_t s_rb_pose_x[WRB_POSE_RING_N];               // v0.1.33 D3/A5: 800 ms pose EMA ring (idle-move + settle-verify)
static int16_t s_rb_pose_y[WRB_POSE_RING_N];
static int16_t s_rb_pose_z[WRB_POSE_RING_N];
static int s_rb_pose_idx = 0;
static int s_rb_pose_n = 0;
static int s_rb_rest_n = 0;
static uint64_t s_rb_last_refill_ms = 0;
static uint64_t s_last_light_ms = 0;

/* ---------------------------------------------------------- layout consts */

static int W, H;          // screen
static int SCENE_H;       // diorama canvas height (>=80% on rect)
static int DOCK_Y;        // unified RPG footer plaque top
static int WL_HIGH, WL_LOW; // waterline range (smaller y = higher tide)

static void compute_layout(GRect bounds) {
  W = bounds.size.w;
  H = bounds.size.h;
#if defined(PBL_RECT)
  // emery 200x228: 188px full diorama (82.5%) + 40px RPG footer plaque
  DOCK_Y  = H - 40;       // 188
  SCENE_H = DOCK_Y;       // 188
  WL_HIGH = 104;          // high tide: 84px underwater depth
  WL_LOW  = 124;          // low tide:  64px underwater depth
#else
  // gabbro 260x260: circular porthole diorama + inset lower-chord RPG plaque
  DOCK_Y  = 198;          // footer occupies 198..260 (all text inside 202..242)
  SCENE_H = DOCK_Y;       // 198
  WL_HIGH = 114;          // high tide: 84px underwater depth
  WL_LOW  = 134;          // low tide:  64px underwater depth
#endif
}

/* ------------------------------------------------------------- helpers */

static GColor rgb(int r, int g, int b) {
  int rq = (r + 42) / 85; if (rq < 0) rq = 0; if (rq > 3) rq = 3;
  int gq = (g + 42) / 85; if (gq < 0) gq = 0; if (gq > 3) gq = 3;
  int bq = (b + 42) / 85; if (bq < 0) bq = 0; if (bq > 3) bq = 3;
  return (GColor){ .argb = (uint8_t)(0xC0 | (rq << 4) | (gq << 2) | bq) };
}

static void px_rect(GContext *ctx, int x, int y, int w, int h, GColor c) {
  if (w <= 0 || h <= 0) return;
  graphics_context_set_fill_color(ctx, c);
  graphics_fill_rect(ctx, GRect(x, y, w, h), 0, GCornerNone);
}

static unsigned hash1(unsigned x) {
  x ^= x >> 13; x *= 2654435761u; x ^= x >> 15;
  return x;
}

static int bayer4_val(int x, int y) {
  static const uint8_t B[4][4] = {
    {  0,  8,  2, 10 },
    { 12,  4, 14,  6 },
    {  3, 11,  1,  9 },
    { 15,  7, 13,  5 }
  };
  return (int)B[y & 3][x & 3];
}

static void fmt_time(int min, char *buf, size_t n) {
  if (min < 0) { snprintf(buf, n, "--"); return; }
  int m = ((min % 1440) + 1440) % 1440;
  snprintf(buf, n, "%02d:%02d", m / 60, m % 60);
}

/* -------------------------------------------------------- 3x5 pixel font */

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

static int px_advance(int scale) { return 4 * scale; }

static int px_string_width(const char *s, int scale) {
  int n = 0;
  for (const char *p = s; *p; p++) n++;
  return (n > 0) ? (n * px_advance(scale) - scale) : 0;
}

static void draw_px_string(GContext *ctx, int x, int y, const char *s,
                           int scale, GColor fill, GColor ink_c) {
  int cx = x;
  for (const char *p = s; *p; p++, cx += px_advance(scale)) {
    const uint8_t *g = glyph_for(*p);
    draw_glyph(ctx, cx - scale, y, g, scale, ink_c);
    draw_glyph(ctx, cx + scale, y, g, scale, ink_c);
    draw_glyph(ctx, cx, y - scale, g, scale, ink_c);
    draw_glyph(ctx, cx, y + scale, g, scale, ink_c);
    draw_glyph(ctx, cx - scale, y - scale, g, scale, ink_c);
    draw_glyph(ctx, cx + scale, y - scale, g, scale, ink_c);
    draw_glyph(ctx, cx - scale, y + scale, g, scale, ink_c);
    draw_glyph(ctx, cx + scale, y + scale, g, scale, ink_c);
    draw_glyph(ctx, cx, y, g, scale, fill);
  }
}

static void draw_px_plain(GContext *ctx, int x, int y, const char *s,
                          int scale, GColor fill) {
  int cx = x;
  for (const char *p = s; *p; p++, cx += px_advance(scale))
    draw_glyph(ctx, cx, y, glyph_for(*p), scale, fill);
}

/* ------------------------------------------- custom 5x7 arcade clock font */

// Rounded chunky 5x7 pixel numerals (bit 4 = left col, bit 0 = right col).
static const uint8_t BIG_DIG[11][7] = {
  {0x0E, 0x1F, 0x1B, 0x1B, 0x1B, 0x1F, 0x0E}, // 0
  {0x06, 0x0E, 0x1E, 0x06, 0x06, 0x06, 0x1F}, // 1
  {0x0E, 0x1F, 0x03, 0x0E, 0x1C, 0x18, 0x1F}, // 2
  {0x0E, 0x1F, 0x03, 0x0E, 0x03, 0x1F, 0x0E}, // 3
  {0x1B, 0x1B, 0x1B, 0x1F, 0x03, 0x03, 0x03}, // 4
  {0x1F, 0x18, 0x1E, 0x03, 0x03, 0x1F, 0x0E}, // 5
  {0x0E, 0x1C, 0x18, 0x1E, 0x1B, 0x1F, 0x0E}, // 6
  {0x1F, 0x1F, 0x03, 0x06, 0x0C, 0x0C, 0x0C}, // 7
  {0x0E, 0x1F, 0x1B, 0x0E, 0x1B, 0x1F, 0x0E}, // 8
  {0x0E, 0x1F, 0x1B, 0x0F, 0x03, 0x07, 0x0E}, // 9
  {0x00, 0x06, 0x06, 0x00, 0x06, 0x06, 0x00}  // : (colon, narrower advance)
};

static int big_char_w(char c, int sc) {
  return (c == ':') ? (3 * sc) : (5 * sc);
}

static int big_string_width(const char *s, int sc) {
  int w = 0;
  for (const char *p = s; *p; p++) {
    w += big_char_w(*p, sc);
    if (*(p + 1)) w += sc + 1;
  }
  return w;
}

static void draw_big_glyph_mask(GContext *ctx, int x, int y, int idx, int sc, GColor c) {
  int cols = (idx == 10) ? 3 : 5;
  int shift_base = (idx == 10) ? 3 : 4;
  graphics_context_set_fill_color(ctx, c);
  for (int r = 0; r < 7; r++) {
    uint8_t bits = BIG_DIG[idx][r];
    for (int col = 0; col < cols; col++) {
      if (bits & (1 << (shift_base - col))) {
        graphics_fill_rect(ctx, GRect(x + col * sc, y + r * sc, sc, sc), 0, GCornerNone);
      }
    }
  }
}

// Arcade beveled pixel clock: deep 3D drop shadow -> crisp black outline ->
// soft warm body -> bright white top bevel highlight.
static void draw_arcade_clock(GContext *ctx, int x, int y, const char *s, int sc,
                              GColor top_hi, GColor body, GColor shade, GColor outl) {
  int cx = x;
  for (const char *p = s; *p; p++) {
    int idx = (*p == ':') ? 10 : (*p >= '0' && *p <= '9') ? (*p - '0') : -1;
    if (idx >= 0) {
      // Drop shadow (+2px down-right)
      draw_big_glyph_mask(ctx, cx + 2, y + 3, idx, sc, outl);
      // 8-way thick crisp outline
      static const int ox[8] = {-2, 0, 2, -2, 2, -2, 0, 2};
      static const int oy[8] = {-2,-2,-2,  0, 0,  2, 2, 2};
      for (int k = 0; k < 8; k++) {
        draw_big_glyph_mask(ctx, cx + ox[k], y + oy[k], idx, sc, outl);
      }
      // Subtle lower bevel shade + crisp main body + bright top highlight
      int cols = (idx == 10) ? 3 : 5;
      int shift_base = (idx == 10) ? 3 : 4;
      for (int r = 0; r < 7; r++) {
        uint8_t bits = BIG_DIG[idx][r];
        for (int col = 0; col < cols; col++) {
          if (bits & (1 << (shift_base - col))) {
            GColor fc = (r <= 1) ? top_hi : (r >= 5) ? shade : body;
            px_rect(ctx, cx + col * sc, y + r * sc, sc, sc, fc);
          }
        }
      }
    }
    cx += big_char_w(*p, sc) + sc + 1;
  }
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

static GColor ink(void)   { return GColorBlack; }
static GColor cream(void) { return GColorPastelYellow; }

/* --------------------------------------------------------- pixel art actors */

static void draw_pixel_star(GContext *ctx, int cx, int cy, GColor fill, GColor hi) {
  static const char *const S7[7] = {
    "...F...",
    "..FHF..",
    "FFHHHFF",
    ".FHHHF.",
    "..FHF..",
    ".FF.FF.",
    ".F...F."
  };
  int x0 = cx - 3, y0 = cy - 3;
  for (int r = 0; r < 7; r++) {
    for (int c = 0; c < 7; c++) {
      char ch = S7[r][c];
      if (ch == 'F') px_rect(ctx, x0 + c, y0 + r, 1, 1, fill);
      else if (ch == 'H') px_rect(ctx, x0 + c, y0 + r, 1, 1, hi);
    }
  }
}

static void draw_moon(GContext *ctx, int cx, int cy, int r, double age, bool halo) {
  double phase = 2.0 * M_PI * age / SYNODIC_D;
  double cp = cos(phase);
  bool waxing = age < SYNODIC_D / 2;
  if (halo) {
    // Soft dotted pixel moon halo
    for (int a = 0; a < 16; a++) {
      double ang = a * M_PI / 8.0;
      int hx = cx + (int)((r + 4) * cos(ang));
      int hy = cy + (int)((r + 4) * sin(ang));
      px_rect(ctx, hx, hy, 1, 1, GColorPastelYellow);
    }
  }
  graphics_context_set_fill_color(ctx, GColorOxfordBlue);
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
    px_rect(ctx, cx + xs, cy + yy, xe - xs + 1, 2, GColorPastelYellow);
  }
}

static void draw_sun(GContext *ctx, int cx, int cy, int r, GColor core, GColor rim) {
  // Smooth continuously rotating pixel rays (2 s per ray spacing, exact match at phase 0)
  double ph_s = anim_phase_sec();
  for (int i = 0; i < 8; i++) {
    double ang = i * M_PI / 4.0 + ph_s * (M_PI / 8.0);
    int rx = cx + (int)((r + 4) * cos(ang));
    int ry = cy + (int)((r + 4) * sin(ang));
    px_rect(ctx, rx - 1, ry - 1, 2, 2, GColorPastelYellow);
  }
  graphics_context_set_fill_color(ctx, core);
  graphics_fill_circle(ctx, GPoint(cx, cy), r);
  graphics_context_set_fill_color(ctx, GColorPastelYellow);
  graphics_fill_circle(ctx, GPoint(cx - 2, cy - 2), r / 2);
  graphics_context_set_stroke_color(ctx, rim);
  graphics_draw_circle(ctx, GPoint(cx, cy), r);
}

static void draw_cloud(GContext *ctx, int x, int y, GColor hi, GColor mid, GColor sh) {
  // Volumetric 3-tone fluffy pixel cloud with dark outline
  px_rect(ctx, x + 5,  y - 1, 10, 1, ink());
  px_rect(ctx, x + 15, y + 1, 9,  1, ink());
  px_rect(ctx, x + 1,  y + 2, 5,  1, ink());
  px_rect(ctx, x - 1,  y + 4, 29, 8, ink());
  px_rect(ctx, x + 5,  y,     10, 5, hi);
  px_rect(ctx, x + 15, y + 2, 8,  5, hi);
  px_rect(ctx, x + 1,  y + 3, 25, 5, mid);
  px_rect(ctx, x,      y + 5, 27, 4, mid);
  px_rect(ctx, x + 1,  y + 8, 25, 3, sh);
}

static void fog_palette(DayPhase ph, GColor *hi, GColor *mid, GColor *lo) {
  if (ph == PH_NIGHT) {
    *hi  = GColorCadetBlue;
    *mid = GColorDarkGray;
    *lo  = GColorOxfordBlue;
  } else if (ph == PH_DAWN) {
    *hi  = GColorPastelYellow;
    *mid = GColorLightGray;
    *lo  = GColorRajah;
  } else if (ph == PH_DUSK) {
    *hi  = GColorRajah;
    *mid = GColorLightGray;
    *lo  = GColorDarkGray;
  } else {
    *hi  = GColorWhite;
    *mid = GColorLightGray;
    *lo  = GColorCadetBlue;
  }
}

// Soft scattered lighthouse halo & diffused wide fog-bloom beam (used ONLY in WX_FOG).
// Replaces the sharp crisp beam cone with a soft, wide, rapidly-attenuating dithered glow.
static void draw_fog_lighthouse_glow(GContext *ctx, int wl_y, DayPhase ph) {
#if defined(PBL_RECT)
  int lh_x = W - 24;
#else
  int lh_x = W - 44;
#endif
  int base_y = wl_y - 10;
  int lan_y = base_y - 17;
  bool night_like = (ph == PH_NIGHT || ph == PH_DUSK);

  // 1) Wide soft scattered beam cone blooming leftward into the mist (rapid falloff)
  int max_d = night_like ? 46 : 36;
  for (int d = 3; d < max_d; d++) {
    int bx = lh_x - d;
    if (bx < 0) break;
    // Much wider spread in fog than clear air
    int half_h = 3 + (d * 2) / 5;
    double dist_f = 1.0 - (double)d / (double)max_d;
    // Rapid atmospheric attenuation in fog
    double att = dist_f * dist_f;
    for (int dy = -half_h; dy <= half_h; dy++) {
      int y = lan_y + dy;
      if (y < 46 || y >= wl_y) continue;
      double lat = 1.0 - (double)abs(dy) / (double)(half_h + 1);
      if (lat <= 0.0) continue;
      double lum = att * lat * (night_like ? 1.15 : 0.85);
      int thr = (int)(lum * 16.0);
      if (thr > bayer4_val(bx, y)) {
        GColor bc;
        if (d < 14 && abs(dy) <= half_h / 2) {
          bc = night_like ? GColorYellow : GColorPastelYellow;
        } else if (d < 26 && lat > 0.45) {
          bc = GColorPastelYellow;
        } else {
          bc = (ph == PH_NIGHT) ? GColorLightGray : GColorWhite;
        }
        px_rect(ctx, bx, y, 1, 1, bc);
      }
    }
  }

  // 2) Soft radial fog halo around the lantern room itself
  int hr = night_like ? 13 : 10;
  for (int dy = -hr; dy <= hr; dy++) {
    int y = lan_y + dy;
    if (y < 44 || y >= wl_y) continue;
    for (int dx = -hr; dx <= hr; dx++) {
      int x = lh_x + dx;
      if (x < 0 || x >= W) continue;
      int d2 = dx * dx + dy * dy;
      if (d2 <= 10 || d2 > hr * hr) continue;
      double r_norm = 1.0 - sqrt((double)d2) / (double)hr;
      double lum = r_norm * r_norm * (night_like ? 1.25 : 0.90);
      if ((int)(lum * 16.0) > bayer4_val(x, y)) {
        GColor hc = (d2 < 38) ? GColorYellow : GColorPastelYellow;
        px_rect(ctx, x, y, 1, 1, hc);
      }
    }
  }

  // Re-stamp crisp bright lantern core so halo blooms naturally outward from the lamp
  px_rect(ctx, lh_x - 3, base_y - 19, 6, 4, GColorYellow);
  px_rect(ctx, lh_x - 1, base_y - 18, 2, 2, GColorWhite);
}

// Organic, depth-layered Bayer-dithered fog banks (used ONLY in WX_FOG).
// plane 0: heavy distance veil swallowing far hills & lower lighthouse (drawn behind boat)
// plane 1: irregular billowing low mist hugging the water + whisper-light foreground wisps
static void draw_fog_plane(GContext *ctx, int wl_y, DayPhase ph, int plane) {
  GColor f_hi, f_mid, f_lo;
  fog_palette(ph, &f_hi, &f_mid, &f_lo);
  // Very slow continuous horizontal drift during animation (0.5 px/s, 120 s cycle)
  double drift = fmod(anim_phase_sec(), 120.0) * 0.5;

  if (plane == 0) {
    // ---- Heavy distance fog swallowing far coast & lighthouse ----
    for (int x = 0; x < W; x++) {
      double wx = (double)x + drift * 0.7;
      // Irregular billowing upper crest of distant fog bank (no straight line!)
      int top_y = wl_y - 24
                - (int)(5.5 * sin(wx * 0.043 + 0.4))
                - (int)(3.0 * cos(wx * 0.115 + 1.9));
      if (top_y < 48) top_y = 48;
      int span = wl_y - top_y;
      if (span < 8) span = 8;

      for (int y = top_y; y < wl_y; y++) {
        double p = (double)(y - top_y) / (double)span; // 0 at top edge -> 1 at waterline
        // Smooth nonlinear density ramp: feathered wispy crest -> heavy veil over distant coast
        double dens = 0.14 + 0.64 * (p * (0.65 + 0.35 * p));
        // Subtle organic horizontal density undulations so it never looks uniform
        dens += 0.08 * sin(wx * 0.075 + (double)y * 0.22);
        if (dens < 0.0) dens = 0.0;
        if (dens > 0.84) dens = 0.84;

        int thr = (int)(dens * 16.0);
        int bv = bayer4_val(x, y);
        if (thr > bv) {
          GColor c = (p > 0.62) ? f_hi : (p > 0.25) ? f_mid : f_lo;
          // At night keep distance fog moody blue-gray, not harsh bright patches
          if (ph == PH_NIGHT && p < 0.72) c = (p > 0.35) ? f_mid : f_lo;
          px_rect(ctx, x, y, 1, 1, c);
        }
      }
    }
  } else {
    // ---- Plane 1A: Irregular billowing low mist bank hugging the water surface ----
    for (int x = 0; x < W; x++) {
      double wx1 = (double)x + drift * 1.1;
      double wx2 = (double)x - drift * 0.4;
      // Uneven pocketed billows with varying heights & natural thinner gaps
      double wave = 0.55 * sin(wx1 * 0.052 + 1.1)
                  + 0.30 * cos(wx2 * 0.128 + 2.6)
                  + 0.15 * sin(wx1 * 0.21);
      int top_y = wl_y - 4 - (int)((wave + 1.0) * 3.8);  // irregular crest ~wl_y-11..wl_y-4
      int bot_y = wl_y + 4 + (int)((wave + 1.0) * 3.2);  // irregular base  ~wl_y+4..wl_y+10
      if (bot_y > SCENE_H - 18) bot_y = SCENE_H - 18;
      int mid_y = wl_y;

      for (int y = top_y; y <= bot_y; y++) {
        double edge;
        if (y <= mid_y) {
          edge = (double)(y - top_y + 1) / (double)(mid_y - top_y + 2);
        } else {
          edge = (double)(bot_y - y + 1) / (double)(bot_y - mid_y + 2);
        }
        // Pockets vary in thickness across x so no uniform strip forms
        double pocket = 0.65 + 0.35 * sin(wx1 * 0.038 + 0.2);
        double dens = edge * pocket * ((ph == PH_NIGHT) ? 0.56 : 0.68);
        if ((int)(dens * 16.0) > bayer4_val(x, y)) {
          GColor c = (abs(y - wl_y) <= 2) ? f_hi : f_mid;
          px_rect(ctx, x, y, 1, 1, c);
        }
      }
    }

    // ---- Plane 1B: Whisper-light thin foreground veil over near boat/air ----
    // Keeps boat & angler crisp while softly blending them into the misty air.
    for (int x = 0; x < W; x++) {
      double wx = (double)x + drift * 1.4;
      int wisp_cy = wl_y - 16 + (int)(4.0 * sin(wx * 0.048 + 2.3));
      int wisp_h  = 4 + (int)(2.5 * (1.0 + cos(wx * 0.092 + 0.7)));
      // Natural breaks between wisps so boat/angler stay clear & legible
      double env = 0.5 + 0.5 * sin(wx * 0.034 - 0.8);
      if (env < 0.30) continue;
      for (int dy = -wisp_h; dy <= wisp_h; dy++) {
        int y = wisp_cy + dy;
        if (y < 52 || y >= wl_y - 2) continue;
        double fall = 1.0 - (double)abs(dy) / (double)(wisp_h + 1);
        double dens = fall * env * ((ph == PH_NIGHT) ? 0.16 : 0.20);
        if ((int)(dens * 16.0) > bayer4_val(x + 2, y + 1)) {
          px_rect(ctx, x, y, 1, 1, f_hi);
        }
      }
    }
  }
}

// Distant rocky peninsula + working coastal pixel lighthouse on the right horizon.
// Lantern lights up warm golden amber and casts a sweeping beam at Night / Dusk / Rain!
static void draw_coast_and_lighthouse(GContext *ctx, int wl_y, DayPhase ph, int weather) {
  bool lit = (ph == PH_NIGHT || ph == PH_DUSK || wx_is_low_vis(weather));
  GColor mtn_far, mtn_near, rock_c, tower_hi, tower_stripe;
  if (ph == PH_NIGHT) {
    mtn_far = GColorOxfordBlue; mtn_near = GColorMidnightGreen;
    rock_c = GColorBlack; tower_hi = GColorLightGray; tower_stripe = GColorDarkCandyAppleRed;
  } else if (weather == WX_STORM) {
    mtn_far = GColorOxfordBlue; mtn_near = GColorBlack;
    rock_c = GColorBlack; tower_hi = GColorLightGray; tower_stripe = GColorDarkCandyAppleRed;
  } else if (weather == WX_FOG) {
    // Heavily muted far coast palette so distant land recedes into the mist
    mtn_far = GColorLightGray; mtn_near = GColorCadetBlue;
    rock_c = GColorDarkGray; tower_hi = GColorLightGray; tower_stripe = GColorBulgarianRose;
  } else if (weather == WX_OVERCAST) {
    mtn_far = GColorDarkGray; mtn_near = GColorCadetBlue;
    rock_c = GColorMidnightGreen; tower_hi = GColorLightGray; tower_stripe = GColorRed;
  } else if (weather == WX_RAIN || weather == WX_SNOW) {
    mtn_far = GColorDarkGray; mtn_near = GColorMidnightGreen;
    rock_c = GColorOxfordBlue; tower_hi = GColorLightGray; tower_stripe = GColorDarkCandyAppleRed;
  } else if (ph == PH_DAWN || ph == PH_DUSK) {
    mtn_far = GColorPurple; mtn_near = GColorBulgarianRose;
    rock_c = GColorOxfordBlue; tower_hi = GColorPastelYellow; tower_stripe = GColorSunsetOrange;
  } else {
    mtn_far = GColorCadetBlue; mtn_near = GColorMayGreen;
    rock_c = GColorDarkGreen; tower_hi = GColorWhite; tower_stripe = GColorRed;
  }

  // Rolling distant island chain across the full horizon right above wl_y
  for (int x = 0; x < W; x += 2) {
    int h1 = 9 + (int)(6.0 * sin(x * 0.032 + 0.5)) + (int)(3.0 * cos(x * 0.09));
    int h2 = 5 + (int)(3.0 * sin(x * 0.065 + 1.8));
    if (h1 < 4) h1 = 4;
    if (h2 < 2) h2 = 2;
    px_rect(ctx, x, wl_y - h1, 2, h1, mtn_far);
    px_rect(ctx, x, wl_y - h2, 2, h2, mtn_near);
  }

  // Right-side coastal headland outcrop holding the lighthouse
#if defined(PBL_RECT)
  int lh_x = W - 24;
#else
  int lh_x = W - 44;
#endif
  px_rect(ctx, lh_x - 14, wl_y - 7, 36, 7, rock_c);
  px_rect(ctx, lh_x - 10, wl_y - 10, 26, 4, mtn_near);
  px_rect(ctx, lh_x - 14, wl_y - 1, 36, 1, ink());

  int base_y = wl_y - 10;
  // Sweeping golden lighthouse cone radiating continuously from lantern window
  // (In WX_FOG, a wide scattered fog-bloom beam is drawn by draw_fog_lighthouse_glow instead.)
  if (lit && weather != WX_FOG) {
    int lan_y = base_y - 17;
    double ph_s = anim_phase_sec();
    // Smooth 4 s breathing beam length (54..44 px) + gentle sweep angle (0 tilt & 54 px at phase 0)
    int max_d = 49 + round_i(5.0 * cos(M_PI * 0.5 * ph_s));
    double beam_tilt = 0.09 * sin(M_PI * 0.5 * ph_s);
    for (int d = 4; d < max_d; d++) {
      int bx = lh_x - d;
      if (bx < 0) break;
      int half_h = 1 + d / 7;
      int cy_beam = lan_y + (int)((double)d * beam_tilt);
      for (int dy = -half_h; dy <= half_h; dy++) {
        // Dense near the lantern, softly tapering dither farther out
        bool draw_px = (d < 16) ? (((bx + dy) & 1) == 0)
                     : (d < 34) ? (((bx + dy * 2) & 3) == 0)
                     :            ((((bx & 3) == 0) && ((dy & 1) == 0)) ||
                                   (((bx & 3) == 2) && ((dy & 1) == 1)));
        if (draw_px) {
          GColor bc = (d < 20 && abs(dy) <= half_h / 2) ? GColorYellow : GColorPastelYellow;
          int py = cy_beam + dy;
          if (py >= 46 && py < wl_y) {
            px_rect(ctx, bx, py, 1, 1, bc);
          }
        }
      }
    }
  }

  // Red-and-white striped pixel lighthouse tower (8x16) + lantern gallery + cupola
  px_rect(ctx, lh_x - 5, base_y - 14, 10, 14, ink());
  px_rect(ctx, lh_x - 4, base_y - 13, 8,  3,  tower_stripe);
  px_rect(ctx, lh_x - 4, base_y - 10, 8,  3,  tower_hi);
  px_rect(ctx, lh_x - 4, base_y - 7,  8,  3,  tower_stripe);
  px_rect(ctx, lh_x - 4, base_y - 4,  8,  4,  tower_hi);
  // Gallery balcony
  px_rect(ctx, lh_x - 6, base_y - 15, 12, 2, ink());
  // Lantern room
  px_rect(ctx, lh_x - 4, base_y - 20, 8, 5, ink());
  px_rect(ctx, lh_x - 3, base_y - 19, 6, 4, lit ? GColorYellow : GColorCeleste);
  if (lit) {
    px_rect(ctx, lh_x - 1, base_y - 18, 2, 2, GColorWhite);
  }
  // Red roof cupola
  px_rect(ctx, lh_x - 4, base_y - 22, 8, 2, tower_stripe);
  px_rect(ctx, lh_x - 2, base_y - 24, 4, 2, tower_stripe);
  px_rect(ctx, lh_x - 1, base_y - 25, 2, 1, ink());
}

// Left weathered wooden pier piling with painted white H/M/L tide marks
// so lunar-transit water level changes read immediately as physical tide!
static void draw_tide_pier_post(GContext *ctx, int px, int wl_y, DayPhase ph) {
  int top_y = WL_HIGH - 22;
  GColor wood_hi = (ph == PH_NIGHT) ? GColorWindsorTan : GColorRajah;
  GColor wood_m  = (ph == PH_NIGHT) ? GColorBulgarianRose : GColorWindsorTan;
  GColor wood_dk = (ph == PH_NIGHT) ? GColorBlack : GColorBulgarianRose;
  GColor moss    = (ph == PH_NIGHT) ? GColorMidnightGreen : GColorDarkGreen;

  // Main vertical timber post rising from seabed to top_y
  px_rect(ctx, px - 1, top_y - 1, 14, SCENE_H - top_y + 1, ink());
  px_rect(ctx, px,     top_y,     3,  SCENE_H - top_y,     wood_hi);
  px_rect(ctx, px + 3, top_y,     6,  SCENE_H - top_y,     wood_m);
  px_rect(ctx, px + 9, top_y,     3,  SCENE_H - top_y,     wood_dk);

  // Dark wet timber + green algae moss below current waterline
  px_rect(ctx, px, wl_y + 1, 12, SCENE_H - wl_y - 1, wood_dk);
  for (int y = wl_y + 2; y < SCENE_H - 10; y += 5) {
    px_rect(ctx, px + ((y & 2) ? 1 : 6), y, 4, 2, moss);
  }

  // Painted wooden cap + mooring rope coil near top
  px_rect(ctx, px - 2, top_y - 2, 16, 4, ink());
  px_rect(ctx, px - 1, top_y - 1, 14, 2, wood_hi);
  px_rect(ctx, px,     top_y + 4, 12, 2, GColorPastelYellow);
  px_rect(ctx, px,     top_y + 7, 12, 2, GColorChromeYellow);

  // Crisp white physical tide-gauge marks at WL_HIGH, mid-tide, and WL_LOW
  int mid_wl = (WL_HIGH + WL_LOW) / 2;
  int marks[3] = { WL_HIGH, mid_wl, WL_LOW };
  for (int i = 0; i < 3; i++) {
    int my = marks[i];
    GColor mc = (my >= wl_y) ? GColorCadetBlue : GColorWhite;
    px_rect(ctx, px + 6, my, 6, 2, mc);
    px_rect(ctx, px + 2, my, 2, 1, mc);
  }
  // Extra minor tick marks every 5px
  for (int my = WL_HIGH + 5; my < WL_LOW; my += 5) {
    if (my == mid_wl) continue;
    px_rect(ctx, px + 9, my, 3, 1, (my >= wl_y) ? GColorCadetBlue : GColorPastelYellow);
  }
  // White water foam ring lapping around the piling at wl_y
  px_rect(ctx, px - 2, wl_y, 16, 2, GColorWhite);
}

// Detailed 22x12 swimming pixel fish & 26x15 heroic arched leaping trophy fish!
static void draw_fish_swim(GContext *ctx, int cx, int cy, int dir,
                           GColor dk, GColor main_c, GColor belly, GColor fin_c,
                           int frame) {
  static const char *const S[12] = {
    ".........OOOOO........",
    "........ODFFFOO.......",
    ".OO...OODDDDDDOO......",
    "ODFO.ODDDDDMMMMDO.....",
    "ODFFOODDDMMMMMMWEO....",
    ".ODFODDDMMMMMMMWEO....",
    ".ODFODMMMMMDMMMMMOO...",
    "ODFFOOMMMMDDBBBBBMO...",
    "ODFO.OOMMBBBBBBBBO....",
    ".OO...OOBBBBBBBBO.....",
    "........OOOOOOOO......",
    "..........OFFO........"
  };
  int x0 = cx - 11, y0 = cy - 6;
  int tail_dy = (frame % 2 != 0) ? 1 : 0;
  GColor outl = ink();
  for (int r = 0; r < 12; r++) {
    for (int c = 0; c < 22; c++) {
      char ch = S[r][c];
      if (ch == '.') continue;
      GColor col;
      switch (ch) {
        case 'O': col = outl; break;
        case 'D': col = dk; break;
        case 'M': col = main_c; break;
        case 'B': col = belly; break;
        case 'F': col = fin_c; break;
        case 'W': col = GColorWhite; break;
        case 'E': col = outl; break;
        default: continue;
      }
      int px = (dir > 0) ? (x0 + c) : (x0 + 21 - c);
      int dy = (c <= 4) ? tail_dy : 0;
      px_rect(ctx, px, y0 + r + dy, 1, 1, col);
    }
  }
}

static void draw_trophy_leap_fish(GContext *ctx, int cx, int cy,
                                  GColor dk, GColor main_c, GColor belly, GColor fin_c) {
  // 26x15 bold arching trophy fish leaping upward & right
  static const char *const L[15] = {
    "...........OOOOOO.........",
    "..........ODFFFFOO........",
    "........OODDDDDDDDOO......",
    ".......ODDDDDMMMMMMDO.....",
    "......ODDDDMMMMMMMMWEO....",
    ".....ODDDDMMMMMMMMMWEO....",
    "....ODDDDMMMMMDMMMMMMOO...",
    "...OODMMMMMMMDDBBBBBBMO...",
    "..ODFOOMMMMMBBBBBBBBBO....",
    ".ODFFO.OOMMBBBBBBBBBBO....",
    "ODFFO....OOBBBBBBBBBO.....",
    "ODFO......OOOOOOOOOO......",
    ".OO........OFFFFO.........",
    "............OOOO..........",
    ".........................."
  };
  int x0 = cx - 13, y0 = cy - 7;
  GColor outl = ink();
  for (int r = 0; r < 14; r++) {
    for (int c = 0; c < 26; c++) {
      char ch = L[r][c];
      if (ch == '.') continue;
      GColor col;
      switch (ch) {
        case 'O': col = outl; break;
        case 'D': col = dk; break;
        case 'M': col = main_c; break;
        case 'B': col = belly; break;
        case 'F': col = fin_c; break;
        case 'W': col = GColorWhite; break;
        case 'E': col = outl; break;
        default: continue;
      }
      px_rect(ctx, x0 + c, y0 + r, 1, 1, col);
    }
  }
}

static void draw_bubble(GContext *ctx, int x, int y, const char *s, GColor bg) {
  int tw = px_string_width(s, 1);
  int bw = (tw + 10 < 15) ? 15 : (tw + 10);
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_rect(ctx, GRect(x, y, bw, 13), 2, GCornersAll);
  graphics_context_set_stroke_color(ctx, ink());
  graphics_draw_rect(ctx, GRect(x, y, bw, 13));
  px_rect(ctx, x + 4, y + 12, 3, 2, bg);
  px_rect(ctx, x + 3, y + 13, 1, 2, ink());
  px_rect(ctx, x + 6, y + 13, 1, 2, ink());
  px_rect(ctx, x + 4, y + 14, 2, 1, ink());
  draw_px_plain(ctx, x + (bw - tw) / 2, y + 4, s, 1, ink());
}

// Shared position of the leaping trophy fish during Major periods so the taut
// fishing line and rod tip flex stay locked to the airborne fish every frame.
// Continuously parameterized over the 8 s leap cycle (exact peak match at phase 0).
static void trophy_fish_pos(int wl_y, int *lx_out, int *ly_out) {
  double ph_s = anim_phase_sec();
  double cyc = fmod(ph_s + 3.0, 8.0);
  int jh = 19 + (int)(12.0 * sin(M_PI * cyc / 8.0));
  int dx = round_i(7.0 * sin(2.0 * M_PI * ph_s / 8.0));
#if defined(PBL_RECT)
  *lx_out = W - 48 + dx;
#else
  *lx_out = W - 76 + dx;
#endif
  *ly_out = wl_y - jh;
}

// Smooth 1px-thin pixel-art cubic Bezier bamboo fishing rod (tapered highlight +
// continuous spine, no midpoint peak or highlight break).
static void draw_bamboo_rod(GContext *ctx, int hx, int hy, int tx, int ty, bool bent_rod) {
  double p0x = (double)hx, p0y = (double)hy;
  double p1x, p1y, p2x, p2y;
  double p3x = (double)tx, p3y = (double)ty;
  int hi_pct;
  if (bent_rod) {
    // Physics fix (v0.1.10): hooked trophy fish is leaping in the air to the
    // upper-right, pulling the rod tip smoothly UPWARD-RIGHT toward the fish.
    double dy = p3y - p0y; // negative (tip higher than hand)
    p1x = p0x + 19.0; p1y = p0y;
    p2x = p0x + 38.0; p2y = p0y + dy * 0.27;
    hi_pct = 82;
  } else {
    // Gentle continuous resting bamboo curve with unbroken highlight taper
    p1x = p0x + 16.0; p1y = p0y - 7.0;
    p2x = p0x + 32.0; p2y = p0y - 12.8;
    hi_pct = 84;
  }

  int16_t rx[96], ry[96];
  int n = 0;
  const int steps = 160;
  for (int i = 0; i <= steps; i++) {
    double t = (double)i / (double)steps;
    double u = 1.0 - t;
    double u2 = u * u, t2 = t * t;
    double fx = u2 * u * p0x + 3.0 * u2 * t * p1x + 3.0 * u * t2 * p2x + t2 * t * p3x;
    double fy = u2 * u * p0y + 3.0 * u2 * t * p1y + 3.0 * u * t2 * p2y + t2 * t * p3y;
    int16_t ix = (int16_t)(fx >= 0.0 ? (fx + 0.5) : (fx - 0.5));
    int16_t iy = (int16_t)(fy >= 0.0 ? (fy + 0.5) : (fy - 0.5));
    if (n > 0 && rx[n - 1] == ix && ry[n - 1] == iy) continue;
    if (n < 96) {
      rx[n] = ix;
      ry[n] = iy;
      n++;
    }
    // Collapse redundant orthogonal L-corners for a crisp 8-connected 1px curve
    while (n >= 3) {
      int dx = abs((int)rx[n - 1] - (int)rx[n - 3]);
      int dy = abs((int)ry[n - 1] - (int)ry[n - 3]);
      if (dx <= 1 && dy <= 1) {
        rx[n - 2] = rx[n - 1];
        ry[n - 2] = ry[n - 1];
        n--;
      } else {
        break;
      }
    }
  }

  int hi_end = (n * hi_pct) / 100;
  for (int i = 0; i < hi_end; i++) {
    px_rect(ctx, rx[i], ry[i] - 1, 1, 1, GColorChromeYellow);
  }
  for (int i = 0; i < n; i++) {
    px_rect(ctx, rx[i], ry[i], 1, 1, GColorWindsorTan);
  }
  px_rect(ctx, tx - 1, ty - 1, 2, 2, GColorPastelYellow);
}

// Crisp 1px Bresenham taut fishing line (optional subtle underside contrast on bright sky)
static void draw_taut_line(GContext *ctx, int x0, int y0, int x1, int y1,
                           GColor main_c, bool with_shadow, GColor shadow_c) {
  int dx = abs(x1 - x0), dy = abs(y1 - y0);
  int sx = (x0 < x1) ? 1 : -1;
  int sy = (y0 < y1) ? 1 : -1;
  int err = dx - dy;
  int x = x0, y = y0;
  while (1) {
    if (with_shadow) px_rect(ctx, x, y + 1, 1, 1, shadow_c);
    px_rect(ctx, x, y, 1, 1, main_c);
    if (x == x1 && y == y1) break;
    int e2 = 2 * err;
    if (e2 > -dy) { err -= dy; x += sx; }
    if (e2 < dx)  { err += dx; y += sy; }
  }
}

// Cozy rocking wooden fishing skiff + glowing bow lantern + detailed straw-hat angler
// + graceful curved bamboo rod + bobber & submerged baited hook!
static void draw_boat_and_angler(GContext *ctx, int bx, int wl_y,
                                 PeriodState ps, DayPhase ph, int weather,
                                 bool fresh) {
  double ph_s = anim_phase_sec();
  // Smooth 2 s continuous hull bob (0 px at phase 0, 0..2 px gentle wave rise/fall)
  int bob_dy = round_i(1.0 - cos(M_PI * ph_s));
  int by = wl_y + bob_dy; // hull waterline reference
  bool lantern_on = (ph == PH_NIGHT || ph == PH_DUSK || wx_is_low_vis(weather));
  bool bent_rod = (ps == PERIOD_MAJOR);

  // ---- Bow lantern pole + warm glowing brass lantern (left bow of skiff) ----
  int lx = bx + 5, ly = by - 19;
  px_rect(ctx, bx + 7, by - 22, 2, 14, ink());
  px_rect(ctx, bx + 7, by - 21, 1, 13, GColorWindsorTan);
  px_rect(ctx, bx + 4, by - 22, 5, 2, ink()); // bracket arm
  if (lantern_on) {
    // Warm amber dither halo radiating around boat lantern
    for (int dy = -8; dy <= 8; dy += 2) {
      for (int dx = -8; dx <= 8; dx += 2) {
        int d2 = dx * dx + dy * dy;
        if (d2 >= 18 && d2 <= 64 && (((dx + dy) & 2) == 0)) {
          px_rect(ctx, lx + dx, ly + dy, 1, 1,
                  (d2 < 36) ? GColorPastelYellow : GColorChromeYellow);
        }
      }
    }
  }
  px_rect(ctx, lx - 3, ly - 3, 6, 7, ink());
  px_rect(ctx, lx - 2, ly - 2, 4, 5, lantern_on ? GColorYellow : GColorBabyBlueEyes);
  if (lantern_on) px_rect(ctx, lx - 1, ly - 1, 2, 3, GColorWhite);
  px_rect(ctx, lx - 3, ly - 4, 6, 2, GColorWindsorTan);

  // ---- Straw-hat angler seated inside the skiff (facing right) ----
  int ax = bx + 20, ay = by - 24;
  // Wide woven straw hat with red hatband
  px_rect(ctx, ax + 3, ay - 6, 8,  1, ink());
  px_rect(ctx, ax + 2, ay - 5, 10, 4, ink());
  px_rect(ctx, ax + 3, ay - 5, 8,  3, GColorChromeYellow);
  px_rect(ctx, ax + 3, ay - 3, 8,  1, GColorRed); // cozy red ribbon band!
  px_rect(ctx, ax - 1, ay - 2, 16, 3, ink());
  px_rect(ctx, ax,     ay - 1, 14, 1, GColorPastelYellow);
  // Warm pixel face
  px_rect(ctx, ax + 3, ay + 1, 8, 6, ink());
  px_rect(ctx, ax + 4, ay + 1, 6, 5, GColorMelon);
  px_rect(ctx, ax + 8, ay + 2, 1, 2, ink());       // bright eye
  px_rect(ctx, ax + 4, ay + 5, 6, 1, GColorRajah); // warm jaw shadow
  // Cozy fishing vest over shirt
  px_rect(ctx, ax + 1, ay + 7, 11, 8, ink());
  px_rect(ctx, ax + 2, ay + 7, 9,  7, GColorCobaltBlue);
  px_rect(ctx, ax + 2, ay + 7, 4,  7, GColorWindsorTan); // vest front
  px_rect(ctx, ax + 6, ay + 8, 5,  2, GColorPictonBlue); // highlight
  // Outstretched arm gripping bamboo rod
  px_rect(ctx, ax + 10, ay + 9, 7, 3, ink());
  px_rect(ctx, ax + 10, ay + 10, 6, 2, GColorMelon);

  // ---- Curved wooden fishing skiff hull (54px wide, 3-tone wood planks!) ----
  // Painted AFTER angler lower torso so angler sits naturally INSIDE the boat!
  // Rim / gunwale
  px_rect(ctx, bx,     by - 10, 54, 3, ink());
  px_rect(ctx, bx + 1, by - 9,  52, 2, GColorRajah);
  // Upper wood plank
  px_rect(ctx, bx + 2, by - 7,  50, 4, ink());
  px_rect(ctx, bx + 3, by - 7,  48, 3, GColorWindsorTan);
  // Trim stripe (warm cream/red nautical accent)
  px_rect(ctx, bx + 4, by - 5,  46, 1, GColorPastelYellow);
  // Lower tapered hull dipping into water
  px_rect(ctx, bx + 5, by - 3,  44, 4, ink());
  px_rect(ctx, bx + 6, by - 3,  42, 3, GColorBulgarianRose);
  px_rect(ctx, bx + 9, by + 1,  36, 3, ink());
  px_rect(ctx, bx + 10,by + 1,  34, 2, GColorBulgarianRose);
  // Subtle wood rib joints
  px_rect(ctx, bx + 16, by - 7, 1, 8, ink());
  px_rect(ctx, bx + 36, by - 7, 1, 8, ink());
  // Water foam wake hugging the boat hull
  px_rect(ctx, bx + 2, by + 1, 50, 1, GColorWhite);
  px_rect(ctx, bx + 6, by + 3, 42, 1, (ph == PH_NIGHT) ? GColorPictonBlue : GColorCeleste);

  // ---- Bamboo fishing rod + line + bobber + submerged baited hook ----
  int hx = ax + 16, hy = ay + 10;
  if (bent_rod) {
    // Major strike: fish is hooked and leaping in the air! Rod flexes smoothly
    // UP-RIGHT toward the airborne fish and taut line runs straight from tip to
    // the leaping fish (no contradictory bobber/underwater hook in water).
    int fish_lx = 0, fish_ly = 0;
    trophy_fish_pos(wl_y, &fish_lx, &fish_ly);
    int tx = hx + 49;
    int ty = fish_ly + 5;
    if (ty < hy - 13) ty = hy - 13;
    if (ty > hy - 4)  ty = hy - 4;
    draw_bamboo_rod(ctx, hx, hy, tx, ty, true);
    bool bright_sky = (ph == PH_DAY &&
                       (weather == WX_CLEAR || weather == WX_CLOUDY ||
                        weather == WX_OVERCAST || weather == WX_FOG));
    draw_taut_line(ctx, tx + 1, ty, fish_lx + 8, fish_ly + 1,
                   GColorWhite, bright_sky, GColorCadetBlue);
  } else {
    int tx = bx + 84;
    int ty = ay - 7;
    draw_bamboo_rod(ctx, hx, hy, tx, ty, false);

    int bob_x = tx + 2;
    int bob_y = wl_y;
    // Line above water
    graphics_context_set_stroke_color(ctx, GColorWhite);
    graphics_draw_line(ctx, GPoint(tx, ty + 1), GPoint(bob_x, bob_y));
    // Submerged fishing line + glowing baited hook (depth reacts to period!)
    int hook_y = (ps == PERIOD_MINOR) ? (wl_y + 15) : (wl_y + 30);
    if (hook_y > SCENE_H - 14) hook_y = SCENE_H - 14;
    for (int y = bob_y + 3; y < hook_y; y += 2) {
      px_rect(ctx, bob_x, y, 1, 1, (ph == PH_NIGHT) ? GColorPictonBlue : GColorCeleste);
    }
    // Tiny silver J-hook + warm bait dot
    px_rect(ctx, bob_x,     hook_y,     2, 3, GColorWhite);
    px_rect(ctx, bob_x - 2, hook_y + 2, 3, 1, GColorWhite);
    px_rect(ctx, bob_x - 2, hook_y + 1, 2, 2, GColorSunsetOrange);

    // Red & white floating pixel bobber + surface ripple
    px_rect(ctx, bob_x - 2, bob_y - 2, 5, 5, ink());
    px_rect(ctx, bob_x - 1, bob_y - 1, 3, 1, GColorRed);
    px_rect(ctx, bob_x - 1, bob_y,     3, 2, GColorWhite);
    px_rect(ctx, bob_x - 5, wl_y + 1, 11, 1, GColorWhite);
  }

  // Expressive action bubble cleanly positioned above angler's hat
  if (ps == PERIOD_MAJOR) {
    draw_bubble(ctx, ax + 10, ay - 22, "!", GColorChromeYellow);
  } else if (ps == PERIOD_NONE && fresh && (fmod(ph_s, 4.0) < 2.0)) {
    int z_dy = (int)(fmod(ph_s, 2.0) * 1.5);
    draw_bubble(ctx, ax + 10, ay - 22 - z_dy, "Z", GColorWhite);
  }
}

/* ------------------------------------------------------------- main scene */

static void scene_update(Layer *layer, GContext *ctx) {
  bool fresh = data_fresh();
  DayPhase ph = day_phase();
  int weather = ((fresh || s_weather_live) && s_data.weather_valid) ? s_data.weather : WX_CLEAR;
  if (weather < WX_CLEAR || weather > WX_OVERCAST) weather = WX_CLEAR;
  int left_min = 0;
  PeriodState ps = fresh ? current_period(&left_min) : PERIOD_NONE;
  double age = fresh ? s_data.moon_age_x100 / 100.0 : moon_age_days(time(NULL));

  // Clear entire canvas dark ink (zero accidental white seams)
  px_rect(ctx, 0, 0, W, H, ink());

  // ---- water level (unchanged real lunar-transit formula) ----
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

  // ---- 3-tier warm dithered sky (0 .. wl_y) ----
  GColor sky_a, sky_b, sky_c;
  if (ph == PH_NIGHT) {
    if (weather == WX_STORM) {
      sky_a = GColorBlack;
      sky_b = GColorOxfordBlue;
      sky_c = GColorImperialPurple;
    } else if (weather == WX_FOG) {
      // Deep blue-gray nocturnal fog sky (never bright gray)
      sky_a = GColorOxfordBlue;
      sky_b = GColorOxfordBlue;
      sky_c = GColorDarkGray;
    } else {
      sky_a = GColorOxfordBlue;
      sky_b = GColorImperialPurple;
      sky_c = GColorPurple;
    }
  } else if (weather == WX_STORM) {
    sky_a = GColorBlack;
    sky_b = GColorOxfordBlue;
    sky_c = GColorDarkGray;
  } else if (weather == WX_FOG) {
    // Desaturated misty sky palette that shifts naturally with time of day
    if (ph == PH_DAWN) {
      sky_a = GColorDarkGray;
      sky_b = GColorRajah;
      sky_c = GColorPastelYellow;
    } else if (ph == PH_DUSK) {
      sky_a = GColorImperialPurple;
      sky_b = GColorDarkGray;
      sky_c = GColorRajah;
    } else {
      sky_a = GColorCadetBlue;
      sky_b = GColorLightGray;
      sky_c = GColorLightGray;
    }
  } else if (weather == WX_RAIN || weather == WX_SNOW) {
    sky_a = GColorOxfordBlue;
    sky_b = GColorMidnightGreen;
    sky_c = GColorCadetBlue;
  } else if (weather == WX_OVERCAST && ph == PH_DAY) {
    sky_a = GColorDarkGray;
    sky_b = GColorCadetBlue;
    sky_c = GColorLightGray;
  } else if (ph == PH_DAWN) {
    sky_a = GColorSunsetOrange;
    sky_b = GColorRajah;
    sky_c = GColorPastelYellow;
  } else if (ph == PH_DUSK) {
    sky_a = GColorImperialPurple;
    sky_b = GColorOrange;
    sky_c = GColorChromeYellow;
  } else {
    sky_a = GColorVividCerulean;
    sky_b = GColorPictonBlue;
    sky_c = GColorCeleste;
  }
  int sy1 = wl_y * 36 / 100;
  int sy2 = wl_y * 72 / 100;
  px_rect(ctx, 0, 0,   W, sy1,       sky_a);
  px_rect(ctx, 0, sy1, W, sy2 - sy1, sky_b);
  px_rect(ctx, 0, sy2, W, wl_y - sy2, sky_c);
  // Soft pixel dither bands between sky tiers
  if (weather == WX_FOG) {
    // Wide organic Bayer-dithered atmospheric sky gradient (no hard tier seams)
    GColor f_hi, f_mid, f_lo;
    fog_palette(ph, &f_hi, &f_mid, &f_lo);
    int band1 = 10;
    for (int y = sy1 - band1; y < sy1 + band1; y++) {
      if (y < 0 || y >= wl_y) continue;
      double p = (double)(y - (sy1 - band1)) / (double)(band1 * 2);
      int thr = (int)(p * 16.0);
      for (int x = 0; x < W; x++) {
        px_rect(ctx, x, y, 1, 1, (thr > bayer4_val(x, y)) ? sky_b : sky_a);
      }
    }
    // Smooth wide Bayer dither across sy2 (sky_b -> sky_c) so dusk/night have zero hard edge
    int band2 = 12;
    for (int y = sy2 - band2; y < sy2 + band2; y++) {
      if (y < 0 || y >= wl_y) continue;
      double p = (double)(y - (sy2 - band2)) / (double)(band2 * 2);
      int thr = (int)(p * 16.0);
      for (int x = 0; x < W; x++) {
        px_rect(ctx, x, y, 1, 1, (thr > bayer4_val(x, y)) ? sky_c : sky_b);
      }
    }
    // Gradually infuse lower sky with milky fog glow toward the horizon
    int haze_top = sy2 - 10;
    if (haze_top < 44) haze_top = 44;
    for (int y = haze_top; y < wl_y; y++) {
      double p = (double)(y - haze_top) / (double)(wl_y - haze_top);
      double dens = p * p * ((ph == PH_NIGHT) ? 0.55 : 0.72);
      int thr = (int)(dens * 16.0);
      for (int x = 0; x < W; x++) {
        if (thr > bayer4_val(x, y)) {
          px_rect(ctx, x, y, 1, 1, (ph == PH_NIGHT && p < 0.70) ? f_mid : f_hi);
        }
      }
    }
  } else {
    for (int y = sy1 - 2; y < sy1 + 2; y++) {
      for (int x = (y & 1) * 2; x < W; x += 4)
        px_rect(ctx, x, y, 2, 1, (y < sy1) ? sky_b : sky_a);
    }
    for (int y = sy2 - 2; y < sy2 + 2; y++) {
      for (int x = (y & 1) * 2; x < W; x += 4)
        px_rect(ctx, x, y, 2, 1, (y < sy2) ? sky_c : sky_b);
    }
  }

  // ---- twinkling stars (night) ----
  if (ph == PH_NIGHT && weather != WX_FOG && weather != WX_STORM) {
    for (int i = 0; i < 20; i++) {
      int sx = hash1(i * 37 + 11) % W;
      int sy = hash1(i * 91 + 5) % (wl_y - 18);
      if (i % 5 == 0) px_rect(ctx, sx, sy, 2, 2, GColorWhite);
      else px_rect(ctx, sx, sy, 1, 1, GColorPastelYellow);
    }
  }

  // ---- sun / real moon in open upper sky (positioned clear of centered clock) ----
  if (ph == PH_DAY && !wx_hides_sun(weather)) {
    double p = 0.5;
    if (fresh && s_data.sunset_min > s_data.sunrise_min) {
      int now = now_minutes();
      p = (double)(now - s_data.sunrise_min) /
          (double)(s_data.sunset_min - s_data.sunrise_min);
      if (p < 0) p = 0;
      if (p > 1) p = 1;
    }
#if defined(PBL_RECT)
    int sx = (p < 0.5) ? (22 + (int)(p * 40)) : (W - 24 - (int)((1.0 - p) * 40));
    int sy = 52 - (int)(26.0 * sin(M_PI * p));
#else
    int sx = (p < 0.5) ? 48 : (W - 48);
    int sy = 62 - (int)(16.0 * sin(M_PI * p));
#endif
    draw_sun(ctx, sx, sy, 7, GColorChromeYellow, GColorOrange);
  } else if (ph == PH_NIGHT) {
#if defined(PBL_RECT)
    draw_moon(ctx, W - 26, 26, 9, age, true);
#else
    draw_moon(ctx, W - 52, 54, 9, age, true);
#endif
  } else if ((ph == PH_DAWN || ph == PH_DUSK) && weather != WX_FOG) {
    GColor sc = (ph == PH_DAWN) ? GColorChromeYellow : GColorOrange;
    int sx = (ph == PH_DAWN) ? 34 : (W - 36);
    draw_sun(ctx, sx, wl_y - 26, 6, sc, GColorRed);
    if (ph == PH_DUSK) draw_moon(ctx, 28, 28, 7, age, true);
  } else if (ph == PH_DUSK && weather == WX_FOG) {
    draw_moon(ctx, 28, 28, 7, age, true);
  }

  // ---- volumetric pixel clouds ----
  GColor cl_hi, cl_mid, cl_sh;
  if (weather == WX_STORM) {
    cl_hi = GColorDarkGray; cl_mid = GColorDarkGray; cl_sh = GColorBlack;
  } else if (weather == WX_FOG) {
    cl_hi = GColorWhite; cl_mid = GColorLightGray; cl_sh = GColorDarkGray;
  } else if (weather == WX_OVERCAST || weather == WX_RAIN || weather == WX_SNOW) {
    cl_hi = GColorLightGray; cl_mid = GColorLightGray; cl_sh = GColorDarkGray;
  } else {
    cl_hi = GColorWhite; cl_mid = GColorWhite; cl_sh = GColorBabyBlueEyes;
  }
  double ph_s = anim_phase_sec();
  int base_sec = (int)floor(ph_s);
  double cshift_f = fmod(ph_s, 48.0) * 0.25;
  int cshift = (int)cshift_f;
  if (weather == WX_CLEAR) {
#if defined(PBL_RECT)
    draw_cloud(ctx, W - 46 - cshift, 44, cl_hi, cl_mid, cl_sh);
#else
    draw_cloud(ctx, W - 76 - (int)(cshift_f * 0.5), 64, cl_hi, cl_mid, cl_sh);
#endif
  } else if (weather == WX_CLOUDY) {
    draw_cloud(ctx, 10 + (int)(cshift_f * 0.5), 46, cl_hi, cl_mid, cl_sh);
    draw_cloud(ctx, W - 44 - cshift, 42, cl_hi, cl_mid, cl_sh);
  } else if (weather == WX_FOG) {
    // Soft outlineless dithered high-mist puffs (no crisp black-outlined clouds in fog)
    GColor f_hi, f_mid, f_lo;
    fog_palette(ph, &f_hi, &f_mid, &f_lo);
    int pshift = (int)(fmod(ph_s, 48.0) * 0.25);
    int px_centers[2] = { 28 + pshift, W - 36 - pshift };
    int py_centers[2] = { 54, 52 };
    for (int k = 0; k < 2; k++) {
      for (int dy = -6; dy <= 6; dy++) {
        int y = py_centers[k] + dy;
        if (y < 44 || y >= wl_y) continue;
        for (int dx = -22; dx <= 22; dx++) {
          int x = px_centers[k] + dx;
          if (x < 0 || x >= W) continue;
          double nd = ((double)(dx * dx) / 484.0) + ((double)(dy * dy) / 36.0);
          if (nd >= 1.0) continue;
          double dens = (1.0 - nd) * ((ph == PH_NIGHT) ? 0.35 : 0.55);
          if ((int)(dens * 16.0) > bayer4_val(x, y)) {
            px_rect(ctx, x, y, 1, 1, (ph == PH_NIGHT) ? f_mid : f_hi);
          }
        }
      }
    }
  } else if (weather == WX_OVERCAST) {
    draw_cloud(ctx, 6 + cshift / 3,   44, cl_hi, cl_mid, cl_sh);
    draw_cloud(ctx, W / 2 - 26,       50, cl_hi, cl_mid, cl_sh);
    draw_cloud(ctx, W / 2 + 6,        48, cl_hi, cl_mid, cl_sh);
    draw_cloud(ctx, W - 38 - cshift / 3, 42, cl_hi, cl_mid, cl_sh);
  } else {
    draw_cloud(ctx, 8,          46, cl_hi, cl_mid, cl_sh);
    draw_cloud(ctx, W / 2 - 14, 52, cl_hi, cl_mid, cl_sh);
    draw_cloud(ctx, W - 44,     44, cl_hi, cl_mid, cl_sh);
  }

  // ---- distant coastal islands + working pixel lighthouse along wl_y ----
  draw_coast_and_lighthouse(ctx, wl_y, ph, weather);

  // ---- Fog Plane 1: heavy distance mist veiling far shore & lighthouse + diffused fog beam ----
  if (weather == WX_FOG) {
    draw_fog_plane(ctx, wl_y, ph, 0);
    draw_fog_lighthouse_glow(ctx, wl_y, ph);
  }

  // ---- full-width underwater aquarium cross-section (0 .. W, wl_y .. SCENE_H) ----
  GColor w_foam, w_hi, w_top, w_mid, w_deep, sand_hi, sand_dk, kelp_c, kelp_hi;
  if (ph == PH_NIGHT) {
    w_foam  = GColorLightGray;  w_hi   = GColorPictonBlue;
    w_top   = GColorDukeBlue;   w_mid  = GColorOxfordBlue; w_deep = GColorBlack;
    sand_hi = GColorDarkGray;   sand_dk= GColorOxfordBlue;
    kelp_c  = GColorMidnightGreen; kelp_hi = GColorDarkGreen;
  } else if (weather == WX_STORM) {
    w_foam  = GColorWhite;      w_hi   = GColorLightGray;
    w_top   = GColorOxfordBlue; w_mid  = GColorOxfordBlue; w_deep = GColorBlack;
    sand_hi = GColorDarkGray;   sand_dk= GColorOxfordBlue;
    kelp_c  = GColorMidnightGreen; kelp_hi = GColorDarkGreen;
  } else if (weather == WX_FOG) {
    w_foam  = GColorWhite;      w_hi   = GColorLightGray;
    w_top   = GColorCadetBlue;  w_mid  = GColorMidnightGreen; w_deep = GColorOxfordBlue;
    sand_hi = GColorWindsorTan; sand_dk= GColorBulgarianRose;
    kelp_c  = GColorDarkGreen;  kelp_hi= GColorMayGreen;
  } else if (weather == WX_OVERCAST && ph == PH_DAY) {
    w_foam  = GColorWhite;      w_hi   = GColorBabyBlueEyes;
    w_top   = GColorCadetBlue;  w_mid  = GColorCobaltBlue; w_deep = GColorOxfordBlue;
    sand_hi = GColorRajah;      sand_dk= GColorWindsorTan;
    kelp_c  = GColorDarkGreen;  kelp_hi= GColorMayGreen;
  } else if (weather == WX_RAIN || weather == WX_SNOW) {
    w_foam  = GColorWhite;      w_hi   = GColorCeleste;
    w_top   = GColorCadetBlue;  w_mid  = GColorMidnightGreen; w_deep = GColorOxfordBlue;
    sand_hi = GColorWindsorTan; sand_dk= GColorBulgarianRose;
    kelp_c  = GColorDarkGreen;  kelp_hi= GColorMayGreen;
  } else if (ph == PH_DAWN || ph == PH_DUSK) {
    w_foam  = GColorPastelYellow; w_hi = GColorRajah;
    w_top   = GColorCobaltBlue; w_mid  = GColorOxfordBlue; w_deep = GColorBlack;
    sand_hi = GColorRajah;      sand_dk= GColorWindsorTan;
    kelp_c  = GColorDarkGreen;  kelp_hi= GColorMayGreen;
  } else {
    w_foam  = GColorWhite;      w_hi   = GColorCeleste;
    w_top   = GColorVividCerulean; w_mid = GColorCobaltBlue; w_deep = GColorOxfordBlue;
    sand_hi = GColorRajah;      sand_dk= GColorWindsorTan;
    kelp_c  = GColorDarkGreen;  kelp_hi= GColorMayGreen;
  }

  int water_h = SCENE_H - wl_y;
  int wy1 = wl_y + water_h * 34 / 100;
  int wy2 = wl_y + water_h * 68 / 100;
  px_rect(ctx, 0, wl_y, W, wy1 - wl_y, w_top);
  px_rect(ctx, 0, wy1,  W, wy2 - wy1,  w_mid);
  px_rect(ctx, 0, wy2,  W, SCENE_H - wy2, w_deep);

  // Smooth dither seams between water depth bands
  for (int y = wy1 - 2; y < wy1 + 2; y++) {
    for (int x = (y & 1) * 2; x < W; x += 4)
      px_rect(ctx, x, y, 2, 1, (y < wy1) ? w_mid : w_top);
  }
  for (int y = wy2 - 2; y < wy2 + 2; y++) {
    for (int x = (y & 1) * 2; x < W; x += 4)
      px_rect(ctx, x, y, 2, 1, (y < wy2) ? w_deep : w_mid);
  }

  // Diagonal shimmering underwater light shafts (sunbeams in day, moonbeams at night)
  if (!wx_hides_sun(weather)) {
    int ray_bases[3] = { W * 28 / 100, W * 58 / 100, W * 82 / 100 };
    int ray_sway = round_i(3.0 * sin(2.0 * M_PI * ph_s / 6.0));
    for (int r = 0; r < 3; r++) {
      for (int dy = 3; dy < water_h - 14; dy += 3) {
        int rx = ray_bases[r] + ray_sway - dy / 3;
        int rw = 5 + dy / 10;
        for (int dx = 0; dx < rw; dx += 3) {
          if (((rx + dx + dy) & 3) == 0) {
            px_rect(ctx, rx + dx, wl_y + dy, 2, 1,
                    (dy < water_h / 2) ? w_hi : w_top);
          }
        }
      }
    }
  }

  // Full-width undulating sandy seabed + pebbles + swaying green kelp beds
  for (int x = 0; x < W; x += 2) {
    int sh = 8 + (int)(3.0 * sin(x * 0.055 + 0.8)) + (int)(1.5 * cos(x * 0.14));
    px_rect(ctx, x, SCENE_H - sh,     2, 2,  sand_hi);
    px_rect(ctx, x, SCENE_H - sh + 2, 2, sh, sand_dk);
  }
  // Seabed rocks & tiny shells
  for (int x = 14; x < W - 12; x += 23) {
    unsigned h = hash1((unsigned)x * 19u);
    int ry = SCENE_H - 7 - (int)(h % 3);
    px_rect(ctx, x, ry, 6, 3, ink());
    px_rect(ctx, x + 1, ry, 4, 2, (ph == PH_NIGHT) ? GColorOxfordBlue : GColorDarkGray);
  }
  // Swaying underwater kelp stalks (smooth continuous phase, exact match at phase 0)
  int kelp_xs[5] = { 24, 34, W - 42, W - 28, W - 18 };
  for (int k = 0; k < 5; k++) {
    int kx = kelp_xs[k];
    int kh = 16 + (k % 3) * 7;
    for (int step = 0; step < kh; step += 2) {
      double sway_f = 0.5 * (1.0 - cos(M_PI * (ph_s + (double)(step / 4 + k)))) +
                      0.5 * sin(M_PI * ph_s) * ((double)step / (double)kh);
      int sway = round_i(sway_f);
      px_rect(ctx, kx + sway, SCENE_H - 8 - step, 2, 2,
              (step % 4 == 0) ? kelp_hi : kelp_c);
    }
  }

  // Shimmering waterline foam & full-depth wave ripples (smooth phase glide)
  px_rect(ctx, 0, wl_y, W, 1, w_hi);
  int fshift = round_i(fmod(ph_s, 3.0) * 6.0) % 18;
  for (int x = -18; x < W + 18; x += 6) {
    int cell = ((x + 18) / 6) % 3;
    int sx = x - fshift;
    if (cell != 2 && sx + 3 > 0 && sx < W) {
      int x0 = (sx < 0) ? 0 : sx;
      int x1 = (sx + 3 > W) ? W : (sx + 3);
      px_rect(ctx, x0, wl_y, x1 - x0, 1, w_foam);
    }
  }
  int rstep = wx_is_choppy(weather) ? 10 : 16;
  for (int ry = wl_y + 6; ry < SCENE_H - 14; ry += 8) {
    GColor rc = (ry < wy1) ? w_hi : (ry < wy2) ? w_top : w_mid;
    int off = (((ry - wl_y) / 8) * 5 + (int)(ph_s * 2.0)) % rstep;
    for (int x = 4 + off; x < W - 4; x += rstep) {
      px_rect(ctx, x, ry, (ry < wy1) ? 5 : 4, 1, rc);
      if (wx_is_choppy(weather) && ry < wy1 && ((x + ry) % 2 == 0)) {
        px_rect(ctx, x - 1, ry + 1, 7, 1, w_foam);
      }
    }
  }

  // ---- left wooden pier tide-post (visual tide gauge!) ----
#if defined(PBL_RECT)
  int pier_x = 3;
  int boat_x = 22;
#else
  int pier_x = 22;
  int boat_x = 42;
#endif
  draw_tide_pier_post(ctx, pier_x, wl_y, ph);

  // ---- hero rocking wooden skiff + lantern + angler + rod + bobber ----
  draw_boat_and_angler(ctx, boat_x, wl_y, ps, ph, weather, fresh);

  // ---- detailed multi-species pixel fish (Major / Minor / Calm 3-state clarity) ----
  GColor f_dk[3], f_main[3], f_belly[3], f_fin[3];
  if (ps == PERIOD_NONE) {
    // Calm: subdued darkened hues resting deep among the kelp
    f_dk[0]    = GColorBlack;         f_main[0]  = GColorDarkGray;
    f_belly[0] = GColorLightGray;     f_fin[0]   = GColorDarkGray;
    f_dk[1]    = GColorBlack;         f_main[1]  = GColorMidnightGreen;
    f_belly[1] = GColorCadetBlue;     f_fin[1]   = GColorOxfordBlue;
    f_dk[2]    = GColorBlack;         f_main[2]  = GColorOxfordBlue;
    f_belly[2] = GColorCadetBlue;     f_fin[2]   = GColorDarkGray;
  } else {
    // Major / Minor: vibrant warm sunlit game palettes
    f_dk[0]    = GColorWindsorTan;       f_main[0]  = GColorChromeYellow;
    f_belly[0] = GColorPastelYellow;     f_fin[0]   = GColorOrange;
    f_dk[1]    = GColorDarkCandyAppleRed;f_main[1]  = GColorSunsetOrange;
    f_belly[1] = GColorMelon;            f_fin[1]   = GColorChromeYellow;
    f_dk[2]    = GColorDarkGreen;        f_main[2]  = GColorSpringBud;
    f_belly[2] = GColorPastelYellow;     f_fin[2]   = GColorChromeYellow;
  }

  int min_fx = pier_x + 26;
  int max_fx = W - 22;
  int span_fx = max_fx - min_fx;
  if (span_fx < 30) span_fx = 30;

  for (int i = 0; i < 3; i++) {
    int dir = (i % 2 == 0) ? 1 : -1;
    int spd = (ps == PERIOD_NONE) ? 2 : 4;
    int prog = ((int)(ph_s * (double)spd) + i * 47 + 22) % span_fx;
    int fx = (dir > 0) ? (min_fx + prog) : (max_fx - prog);

    if (ps == PERIOD_MAJOR && i == 0) {
      // Heroic 26x15 golden trophy fish leaping HIGH out of the water on the right!
      int lx = 0, ly = 0;
      trophy_fish_pos(wl_y, &lx, &ly);
      int jh = wl_y - ly;
      int launch_x = lx - 18;

      // Shadowed droplet leap arc from waterline to airborne tail
      for (int st = 0; st < 5; st++) {
        double t = (double)st / 4.0;
        int ax = launch_x + (int)(t * 15.0);
        int ay = wl_y - 3 - (int)(sin(t * M_PI * 0.6) * (jh - 5));
        px_rect(ctx, ax, ay + 1, 2, 2, w_top);
        px_rect(ctx, ax, ay,     2, 2, GColorWhite);
      }
      // Big splash crown + spray droplets on surface
      px_rect(ctx, launch_x - 9,  wl_y,     20, 2, w_top);
      px_rect(ctx, launch_x - 8,  wl_y - 1, 18, 2, GColorWhite);
      px_rect(ctx, launch_x - 12, wl_y + 2, 26, 1, w_hi);
      px_rect(ctx, launch_x - 6,  wl_y - 6, 2,  4, GColorWhite);
      px_rect(ctx, launch_x + 1,  wl_y - 9, 2,  6, GColorWhite);
      px_rect(ctx, launch_x + 8,  wl_y - 6, 2,  4, GColorWhite);
      px_rect(ctx, lx - 15, ly + 4, 2, 2, w_top);
      px_rect(ctx, lx - 14, ly + 3, 2, 2, GColorWhite);
      px_rect(ctx, lx + 14, ly - 1, 2, 2, w_top);
      px_rect(ctx, lx + 13, ly - 2, 2, 2, GColorWhite);

      draw_trophy_leap_fish(ctx, lx, ly, f_dk[0], f_main[0], f_belly[0], f_fin[0]);
      continue;
    }

    int fy;
    if (ps == PERIOD_MAJOR) {
      fy = wl_y + 18 + (i - 1) * 20;
    } else if (ps == PERIOD_MINOR) {
      // Minor: grazing high near the surface + continuously expanding feeding ripples + bubbles
      if (i == 0) {
        fx = boat_x + 106 + round_i(-4.0 * cos(M_PI * 0.5 * ph_s));
        if (fx > W - 26) fx = W - 26;
        dir = -1; // facing toward the dangling baited hook!
        fy = wl_y + 11 + round_i(-1.0 * cos(M_PI * ph_s));
        int rx = fx - 9;
        int rip = round_i(3.0 * (0.5 - 0.5 * cos(M_PI * ph_s)));
        px_rect(ctx, rx - 10 - rip, wl_y + 1, 20 + rip * 2, 1, w_mid);
        px_rect(ctx, rx - 9  - rip, wl_y,     18 + rip * 2, 1, GColorWhite);
        px_rect(ctx, rx - 13 - rip, wl_y + 3, 26 + rip * 2, 1, GColorWhite);
        px_rect(ctx, rx - 6  - rip, wl_y + 5, 12 + rip * 2, 1, w_hi);
        px_rect(ctx, rx - 1,  wl_y - 4, 2,  2, w_top);
        px_rect(ctx, rx - 1,  wl_y - 5, 2,  2, GColorWhite);
      } else {
        fy = wl_y + 16 + i * 13;
        if (i == 1) {
          int rip1 = round_i(2.0 * (0.5 - 0.5 * cos(M_PI * ph_s)));
          px_rect(ctx, fx - 8 - rip1, wl_y,     16 + rip1 * 2, 1, GColorWhite);
          px_rect(ctx, fx - 5 - rip1, wl_y + 2, 10 + rip1 * 2, 1, w_hi);
        }
      }
    } else {
      // Calm: deep near the sandy seabed among kelp
      fy = SCENE_H - 17 - i * 11;
      if (fy < wl_y + 22) fy = wl_y + 22;
    }
    if (fy > SCENE_H - 14) fy = SCENE_H - 14;
    draw_fish_swim(ctx, fx, fy, dir, f_dk[i], f_main[i], f_belly[i], f_fin[i], base_sec);

    // Subtle rising underwater air bubble near active fish (continuous 6 s cycle)
    if (ps != PERIOD_NONE && i == 1) {
      int bub_y = fy - 10 - (int)(fmod(ph_s, 6.0) * 2.0);
      if (bub_y > wl_y + 3) px_rect(ctx, fx + 8 * dir, bub_y, 2, 2, GColorWhite);
    }
  }

  // ---- rain / snow / fog / thunderstorm atmospheric overlays ----
  if (weather == WX_RAIN || weather == WX_SNOW || weather == WX_STORM) {
    int count = (weather == WX_STORM) ? 38 : 26;
    for (int i = 0; i < count; i++) {
      int x = (hash1(i * 53) + (int)(ph_s * 7.0)) % W;
      int y = (hash1(i * 97) + (int)(ph_s * 29.0)) % wl_y;
      if (weather == WX_SNOW) {
        px_rect(ctx, x, y, 2, 2, GColorWhite);
      } else {
        px_rect(ctx, x, y, 1, 2, GColorWhite);
        px_rect(ctx, x - 1, y + 2, 1, 2, GColorCeleste);
      }
    }
    // Crisp pixel zigzag lightning bolt dropping from center thundercloud into open sky
    if (weather == WX_STORM && (base_sec % 3 != 2)) {
#if defined(PBL_RECT)
      int bx0 = 104;
      int by0 = 62;
#else
      int bx0 = 132;
      int by0 = 62;
#endif
      // Upper stroke down-left, jog right, lower strike down-left
      for (int s = 0; s < 9; s++) {
        px_rect(ctx, bx0 - s / 2,     by0 + s, 3, 1, GColorYellow);
        px_rect(ctx, bx0 - s / 2 + 1, by0 + s, 1, 1, GColorWhite);
      }
      px_rect(ctx, bx0 - 4, by0 + 9, 8, 2, GColorYellow);
      px_rect(ctx, bx0 - 3, by0 + 9, 6, 1, GColorWhite);
      for (int s = 0; s < 11; s++) {
        px_rect(ctx, bx0 + 2 - s / 2,     by0 + 11 + s, 2, 1, GColorYellow);
        px_rect(ctx, bx0 + 2 - s / 2,     by0 + 11 + s, 1, 1, GColorWhite);
      }
    }
  } else if (weather == WX_FOG) {
    // ---- Fog Plane 2 & 3: irregular low water-hugging mist + thin foreground veil ----
    draw_fog_plane(ctx, wl_y, ph, 1);
  }

  // ---- top-center chunky beveled 5x7 arcade pixel clock + date badge ----
  time_t now_t = time(NULL);
  struct tm *lt = localtime(&now_t);
  char tbuf[8];
  if (clock_is_24h_style()) {
    snprintf(tbuf, sizeof(tbuf), "%02d:%02d", lt->tm_hour, lt->tm_min);
  } else {
    int h12 = lt->tm_hour % 12; if (h12 == 0) h12 = 12;
    snprintf(tbuf, sizeof(tbuf), "%d:%02d", h12, lt->tm_min);
  }
  int clock_sc = 3;
  int cw = big_string_width(tbuf, clock_sc);
  int cx = (W - cw) / 2;
#if defined(PBL_RECT)
  int cy = 7;
#else
  int cy = 17;
#endif
  draw_arcade_clock(ctx, cx, cy, tbuf, clock_sc,
                    GColorWhite, GColorWhite, GColorPastelYellow, ink());

  const WatchStrings *ws = &WATCH_I18N[s_lang];
  char dbuf[28];
  snprintf(dbuf, sizeof(dbuf), "%s %02d.%02d", ws->wd[lt->tm_wday],
           lt->tm_mon + 1, lt->tm_mday);
  if (s_lang == LANG_EN) {
    int dw = px_string_width(dbuf, 2);
    draw_px_string(ctx, (W - dw) / 2, cy + 25, dbuf, 2, cream(), ink());
  } else {
    GFont fnt = watch_i18n_font();
    graphics_context_set_text_color(ctx, ink());
    graphics_draw_text(ctx, dbuf, fnt, GRect(1, cy + 24, W, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    graphics_draw_text(ctx, dbuf, fnt, GRect(-1, cy + 24, W, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    graphics_draw_text(ctx, dbuf, fnt, GRect(0, cy + 25, W, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    graphics_draw_text(ctx, dbuf, fnt, GRect(0, cy + 23, W, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    graphics_context_set_text_color(ctx, cream());
    graphics_draw_text(ctx, dbuf, fnt, GRect(0, cy + 24, W, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  // ---- unified RPG dark-slate & warm-gold framed footer plaque ----
  GColor dock_bg  = s_invert ? cream() : ink();
  GColor dock_fg  = s_invert ? ink()   : cream();
  GColor dock_rim = s_invert ? ink()   : GColorChromeYellow;

  px_rect(ctx, 0, DOCK_Y, W, H - DOCK_Y, dock_bg);
  // Crisp warm-gold top frame rule separating diorama & RPG footer
  px_rect(ctx, 0, DOCK_Y,     W, 1, ink());
  px_rect(ctx, 0, DOCK_Y + 1, W, 1, dock_rim);

  // 1) Integrated 24h Solunar Timeline Ribbon (5px tall, cleanly inset on round!)
#if defined(PBL_RECT)
  int rib_x = 6, rib_w = W - 12;
#else
  int rib_x = 46, rib_w = W - 92; // 168px centered safely inside round chord!
#endif
  int rib_y = DOCK_Y + 4;
  px_rect(ctx, rib_x, rib_y, rib_w, 5, s_invert ? GColorLightGray : GColorOxfordBlue);
  int now = now_minutes();
  for (int hh = 0; hh < 24; hh++) {
    int cell_x = rib_x + hh * rib_w / 24;
    int cell_w = (hh + 1) * rib_w / 24 - hh * rib_w / 24;
    if (cell_w > 1) cell_w -= 1;
    int kind = 0;
    int mid = hh * 60 + 30;
    for (int i = 0; i < 2; i++) {
      if (fresh && in_period(mid, s_data.min_s[i], s_data.min_e[i])) kind = 1;
      if (fresh && in_period(mid, s_data.maj_s[i], s_data.maj_e[i])) kind = 2;
    }
    if (kind == 2) px_rect(ctx, cell_x, rib_y,     cell_w, 5, GColorChromeYellow);
    else if (kind == 1) px_rect(ctx, cell_x, rib_y + 2, cell_w, 3, GColorMayGreen);
  }
  int cur_x = rib_x + now * rib_w / 1440;
  px_rect(ctx, cur_x - 1, rib_y - 1, 3, 7, GColorRed);
  px_rect(ctx, cur_x,     rib_y,     1, 5, GColorWhite);

  // 2) Color-coded Solunar Status Pill Row
  char msg[48];
  GColor pill_bg, pill_fg;
  if (!fresh) {
    snprintf(msg, sizeof(msg), "%s", ws->waiting_gps);
    pill_bg = GColorDarkGray; pill_fg = GColorWhite;
  } else if (ps == PERIOD_MAJOR) {
    snprintf(msg, sizeof(msg), ws->major_left_fmt, left_min);
    pill_bg = GColorChromeYellow; pill_fg = ink();
  } else if (ps == PERIOD_MINOR) {
    snprintf(msg, sizeof(msg), ws->minor_left_fmt, left_min);
    pill_bg = GColorMayGreen; pill_fg = ink();
  } else {
    int nxt = next_period_start();
    if (nxt >= 0) {
      char b[8]; fmt_time(nxt, b, sizeof(b));
      snprintf(msg, sizeof(msg), ws->next_bite_fmt, b);
    } else {
      snprintf(msg, sizeof(msg), "%s", ws->calm);
    }
    pill_bg = s_invert ? ink() : GColorOxfordBlue;
    pill_fg = cream();
  }
  int st_y = DOCK_Y + 12;
  if (s_lang == LANG_EN) {
    int mw = px_string_width(msg, 2);
    int pw = mw + 14;
    int px0 = (W - pw) / 2;
    graphics_context_set_fill_color(ctx, pill_bg);
    graphics_fill_rect(ctx, GRect(px0, st_y, pw, 12), 2, GCornersAll);
    draw_px_plain(ctx, px0 + 7, st_y + 1, msg, 2, pill_fg);
  } else {
    GFont fnt = watch_i18n_font();
    GSize sz = graphics_text_layout_get_content_size(
      msg, fnt, GRect(0, 0, W - 20, 18), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter);
    int pw = sz.w + 14;
    if (pw > W - 12) pw = W - 12;
    int px0 = (W - pw) / 2;
    graphics_context_set_fill_color(ctx, pill_bg);
    graphics_fill_rect(ctx, GRect(px0, st_y - 1, pw, 14), 2, GCornersAll);
    graphics_context_set_text_color(ctx, pill_fg);
    graphics_draw_text(ctx, msg, fnt, GRect(px0 + 2, st_y - 2, pw - 4, 16),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  }

  // 3) Crisp Iconized Bottom Metrics Row (Sunrise · Sunset · Moon% · Score)
  int met_y = DOCK_Y + 27;
#if defined(PBL_RECT)
  int ix = 7;
  int gap = 9;
#else
  int ix = 64;
  int gap = 5;
#endif
  if (fresh && s_data.sunrise_min >= 0 && s_data.sunset_min >= 0) {
    char b1[8], b2[8], ib[12];
    fmt_time(s_data.sunrise_min, b1, sizeof(b1));
    fmt_time(s_data.sunset_min, b2, sizeof(b2));
    // Sunrise icon
    graphics_context_set_fill_color(ctx, GColorChromeYellow);
    graphics_fill_circle(ctx, GPoint(ix + 3, met_y + 4), 3);
    px_rect(ctx, ix + 3, met_y - 1, 1, 1, GColorPastelYellow);
    snprintf(ib, sizeof(ib), "%s", b1);
    draw_px_plain(ctx, ix + 8, met_y + 2, ib, 1, dock_fg);
    ix += 8 + px_string_width(ib, 1) + gap;
    // Sunset icon
    graphics_context_set_fill_color(ctx, GColorOrange);
    graphics_fill_circle(ctx, GPoint(ix + 3, met_y + 4), 3);
    snprintf(ib, sizeof(ib), "%s", b2);
    draw_px_plain(ctx, ix + 8, met_y + 2, ib, 1, dock_fg);
    ix += 8 + px_string_width(ib, 1) + gap;
    // Real Moon phase mini-disc + illum %
    draw_moon(ctx, ix + 4, met_y + 4, 3, age, false);
    snprintf(ib, sizeof(ib), "%d%%", (int)s_data.moon_illum);
    draw_px_plain(ctx, ix + 10, met_y + 2, ib, 1, dock_fg);
    ix += 10 + px_string_width(ib, 1) + gap;
  } else {
    draw_px_plain(ctx, ix, met_y + 2, "--", 1, dock_fg);
  }
  if (fresh) {
    char scb[12];
    snprintf(scb, sizeof(scb), "%d", (int)s_data.score);
#if defined(PBL_RECT)
    int sw = px_string_width(scb, 1);
    int rx = W - 7 - sw;
    draw_pixel_star(ctx, rx - 6, met_y + 4, GColorChromeYellow, GColorPastelYellow);
    draw_px_plain(ctx, rx, met_y + 2, scb, 1, dock_fg);
#else
    draw_pixel_star(ctx, ix + 3, met_y + 4, GColorChromeYellow, GColorPastelYellow);
    draw_px_plain(ctx, ix + 9, met_y + 2, scb, 1, dock_fg);
#endif
  }
}

/* ------------------------------------------------------------ detail page */

static void detail_draw_i18n_row(GContext *ctx, GFont fnt, int x, int y, int w,
                                 const char *text, GColor fg, GTextAlignment align) {
  graphics_context_set_text_color(ctx, fg);
  graphics_draw_text(ctx, text, fnt, GRect(x, y - 2, w, 18),
                     GTextOverflowModeTrailingEllipsis, align, NULL);
}

static void detail_update(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  bool fresh = data_fresh();
  const WatchStrings *ws = &WATCH_I18N[s_lang];
  bool is_en = (s_lang == LANG_EN);
  GFont fnt = is_en ? NULL : watch_i18n_font();

  GColor bg = s_invert ? cream() : ink();
  GColor fg = s_invert ? ink() : cream();
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_rect(ctx, b, 0, GCornerNone);
  graphics_context_set_stroke_color(ctx, fg);
  graphics_draw_rect(ctx, GRect(5, 5, b.size.w - 10, b.size.h - 10));

  int y = 14;
  if (is_en) {
    int tw = px_string_width(ws->detail_title, 2);
    draw_px_string(ctx, (b.size.w - tw) / 2, y, ws->detail_title, 2, fg,
                   s_invert ? cream() : rgb(120, 100, 140));
  } else {
    detail_draw_i18n_row(ctx, fnt, 10, y, b.size.w - 20, ws->detail_title, fg, GTextAlignmentCenter);
    px_rect(ctx, 24, y + 16, b.size.w - 48, 1, s_invert ? ink() : GColorChromeYellow);
  }
  y += 16 + 10;

  char line[64], a[8], e[8];
#if defined(PBL_RECT)
  int lx = is_en ? 16 : 14;
  int row_w = b.size.w - lx - 10;
#else
  int lx = is_en ? 16 : 36;
  int row_w = b.size.w - lx * 2;
#endif

  if (!fresh) {
    if (is_en) {
      int w1 = px_string_width(ws->detail_wait1, 2);
      int w2 = px_string_width(ws->detail_wait2, 2);
      draw_px_plain(ctx, (b.size.w - w1) / 2, y + 20, ws->detail_wait1, 2, fg);
      draw_px_plain(ctx, (b.size.w - w2) / 2, y + 34, ws->detail_wait2, 2, fg);
    } else {
      detail_draw_i18n_row(ctx, fnt, 12, y + 20, b.size.w - 24, ws->detail_wait1, fg, GTextAlignmentCenter);
      detail_draw_i18n_row(ctx, fnt, 12, y + 38, b.size.w - 24, ws->detail_wait2, fg, GTextAlignmentCenter);
    }
    y += 56;
  } else {
    const char *lbl[4] = { ws->lbl_major, ws->lbl_major, ws->lbl_minor, ws->lbl_minor };
    int32_t ss[4] = { s_data.maj_s[0], s_data.maj_s[1], s_data.min_s[0], s_data.min_s[1] };
    int32_t ee[4] = { s_data.maj_e[0], s_data.maj_e[1], s_data.min_e[0], s_data.min_e[1] };
    for (int i = 0; i < 4; i++) {
      if (ss[i] < 0) continue;
      fmt_time(ss[i], a, sizeof(a));
      fmt_time(ee[i], e, sizeof(e));
      snprintf(line, sizeof(line), "%s  %s-%s", lbl[i], a, e);
      GColor dot = (i < 2) ? GColorChromeYellow : GColorMayGreen;
      px_rect(ctx, lx, y + 2, 8, 8, dot);
      if (is_en) {
        draw_px_plain(ctx, lx + 14, y, line, 2, fg);
      } else {
        detail_draw_i18n_row(ctx, fnt, lx + 13, y, row_w - 13, line, fg, GTextAlignmentLeft);
      }
      y += 16;
    }
    fmt_time(s_data.moonrise_min, a, sizeof(a));
    fmt_time(s_data.moonset_min, e, sizeof(e));
    snprintf(line, sizeof(line), ws->rise_set_fmt, a, e);
    if (is_en) draw_px_plain(ctx, lx, y, line, 2, fg);
    else       detail_draw_i18n_row(ctx, fnt, lx, y, row_w, line, fg, GTextAlignmentLeft);
    y += 16;
    fmt_time(s_data.transit_up, a, sizeof(a));
    fmt_time(s_data.transit_down, e, sizeof(e));
    snprintf(line, sizeof(line), ws->transit_fmt, a, e);
    if (is_en) draw_px_plain(ctx, lx, y, line, 2, fg);
    else       detail_draw_i18n_row(ctx, fnt, lx, y, row_w, line, fg, GTextAlignmentLeft);
    y += 16;
  }

  double age = fresh ? s_data.moon_age_x100 / 100.0 : moon_age_days(time(NULL));
  double ill = fresh ? s_data.moon_illum / 100.0 : (1 - cos(2 * M_PI * age / SYNODIC_D)) / 2;
  int pidx = (int)(age / (SYNODIC_D / 8) + 0.5) % 8;
  draw_moon(ctx, lx + 6, y + 6, 5, age, false);
  snprintf(line, sizeof(line), "%s", ws->phase[pidx & 7]);
  if (is_en) draw_px_plain(ctx, lx + 16, y, line, 2, fg);
  else       detail_draw_i18n_row(ctx, fnt, lx + 16, y, row_w - 16, line, fg, GTextAlignmentLeft);
  y += 16;
  int age_x10 = (int)(age * 10 + 0.5);
  snprintf(line, sizeof(line), ws->age_illum_fmt, age_x10 / 10,
           age_x10 % 10, (int)(ill * 100 + 0.5));
  if (is_en) draw_px_plain(ctx, lx, y, line, 2, fg);
  else       detail_draw_i18n_row(ctx, fnt, lx, y, row_w, line, fg, GTextAlignmentLeft);
  y += 16;
  if (fresh) {
    snprintf(line, sizeof(line), ws->score_fmt, (int)s_data.score);
    if (is_en) draw_px_plain(ctx, lx, y, line, 2, fg);
    else       detail_draw_i18n_row(ctx, fnt, lx, y, row_w, line, fg, GTextAlignmentLeft);
    y += 16;
    if (s_show_press && s_data.press_valid) {
      int tr_idx = (s_data.press_trend == 1) ? 1 : (s_data.press_trend == 2) ? 2 : 0;
      snprintf(line, sizeof(line), ws->press_fmt, (int)(s_data.press_x10 / 10),
               (int)(s_data.press_x10 % 10), ws->trend[tr_idx]);
      if (is_en) draw_px_plain(ctx, lx, y, line, 2, fg);
      else       detail_draw_i18n_row(ctx, fnt, lx, y, row_w, line, fg, GTextAlignmentLeft);
      y += 16;
    }
  }
}

/* ------------------------------------------------------------ input/timers */

static int normalize_anim_mode(int v) {
  return (v == ANIM_MODE_OFF) ? ANIM_MODE_OFF : ANIM_MODE_LOOKING;
}

static int normalize_anim_duration(int v) {
  if (v == 0 || v == 5 || v == 8 || v == 15) return v;
  return ANIM_DURATION_DEFAULT;
}

static int normalize_data_refresh(int v) {
  if (v == 15 || v == 30 || v == 60) return v;
  return 30;
}

static uint64_t now_epoch_ms(void) {
  time_t s = 0;
  uint16_t ms = 0;
  time_ms(&s, &ms);
  return (uint64_t)s * 1000ULL + (uint64_t)ms;
}

static void cancel_anim_timer(void) {
  if (s_anim_timer) {
    app_timer_cancel(s_anim_timer);
    s_anim_timer = NULL;
  }
}

static void cancel_away_timer(void) {
  if (s_away_timer) {
    app_timer_cancel(s_away_timer);
    s_away_timer = NULL;
  }
}

static void cancel_interact_timer(void) {
  if (s_interact_timer) {
    app_timer_cancel(s_interact_timer);
    s_interact_timer = NULL;
  }
  s_interact_active = false;
}

static void cancel_deadline_timer(void) {
  if (s_deadline_timer) {
    app_timer_cancel(s_deadline_timer);
    s_deadline_timer = NULL;
  }
  s_play_deadline_ms = 0;
}

static void stop_anim_timers(void) {
  cancel_anim_timer();
  cancel_away_timer();
  cancel_interact_timer();
  cancel_deadline_timer();
}

static void freeze_animation(const char *reason) {
  bool was_playing = s_anim_playing;
  stop_anim_timers();
  s_anim_playing = false;
  // Always settle on canonical static frame 0 (level boat, peak heroic leap in Major)
  bool frame_reset = (s_phase_ticks != 0);
  s_phase_ticks = 0;
  if (s_scene && (was_playing || frame_reset)) {
    layer_mark_dirty(s_scene);
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_ANIM freeze reason=%s was=%d ticks=%d",
          reason, was_playing ? 1 : 0, s_phase_ticks);
}

static void deadline_freeze_cb(void *data) {
  (void)data;
  s_deadline_timer = NULL;
  s_play_deadline_ms = 0;
  freeze_animation("duration_cap");
}

static void arm_play_deadline(uint32_t cap_ms) {
  cancel_deadline_timer();
  if (cap_ms == 0) return; // 0 = until you look away (no cap)
  s_play_deadline_ms = now_epoch_ms() + (uint64_t)cap_ms;
  s_deadline_timer = app_timer_register(cap_ms, deadline_freeze_cb, NULL);
}

static void timer_cb(void *data) {
  (void)data;
  s_anim_timer = NULL;
  if (s_anim_mode != ANIM_MODE_LOOKING || !s_anim_playing ||
      window_stack_get_top_window() != s_win) {
    return;
  }
  if (s_play_deadline_ms > 0 && now_epoch_ms() >= s_play_deadline_ms) {
    freeze_animation("duration_cap");
    return;
  }
  s_phase_ticks++;
  if (s_scene) layer_mark_dirty(s_scene);
  APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_ANIM tick ticks=%d ph100=%d view=%d inter=%d",
          s_phase_ticks, s_phase_ticks * 25, s_gaze_viewing ? 1 : 0, s_interact_active ? 1 : 0);
  s_anim_timer = app_timer_register(ANIM_FRAME_MS, timer_cb, NULL);
}

static void start_anim_playing(const char *reason, bool reset_deadline) {
  if (s_anim_mode != ANIM_MODE_LOOKING) return;
  if (window_stack_get_top_window() != s_win) return;

  cancel_away_timer();
  bool already_playing = (s_anim_playing && s_anim_timer != NULL);

  if (!already_playing || reset_deadline) {
    uint32_t dur_ms = (s_anim_duration_sec > 0) ? ((uint32_t)s_anim_duration_sec * 1000U) : 0U;
    arm_play_deadline(dur_ms);
  }

  if (already_playing) return;

  s_anim_playing = true;
  s_phase_ticks++;
  if (s_scene) layer_mark_dirty(s_scene);
  cancel_anim_timer();
  s_anim_timer = app_timer_register(ANIM_FRAME_MS, timer_cb, NULL);
  APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_ANIM play reason=%s ticks=%d dur=%d",
          reason, s_phase_ticks, s_anim_duration_sec);
}

static void away_freeze_cb(void *data) {
  (void)data;
  s_away_timer = NULL;
  if (s_gaze_viewing || s_interact_active) return;
  freeze_animation("gaze_away");
}

static void interact_end_cb(void *data) {
  (void)data;
  s_interact_timer = NULL;
  s_interact_active = false;
  if (s_gaze_viewing && s_anim_mode == ANIM_MODE_LOOKING &&
      window_stack_get_top_window() == s_win) {
    // Still looking at the watch: keep playing smoothly until duration_cap or wrist lowers
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_ANIM interact_end keep_viewing ticks=%d", s_phase_ticks);
    return;
  }
  freeze_animation("interact_end");
}

static void trigger_interact_window(const char *reason) {
  if (s_anim_mode != ANIM_MODE_LOOKING) return;
  cancel_away_timer();
  cancel_interact_timer();
  s_interact_active = true;
  uint32_t win_ms = INTERACT_WINDOW_MS;
  if (s_anim_duration_sec > 0) {
    uint32_t dur_ms = (uint32_t)s_anim_duration_sec * 1000U;
    if (dur_ms < win_ms) win_ms = dur_ms;
  }
  s_interact_timer = app_timer_register(win_ms, interact_end_cb, NULL);
  if (window_stack_get_top_window() == s_win) {
    start_anim_playing(reason, true);
  }
}

static bool is_viewing_pose(void) {
  return s_accel_subscribed &&
         (s_gaze_viewing || s_b_viewing || (s_raise_sens > 0 && s_rtw.state == RTW_VIEWING));
}

static void mark_user_interaction(uint64_t ts_ms) {
  (void)ts_ms;
  s_has_interact = true;
  s_last_interact_ms = s_rtw_clock_ms;
}

static void rtw_update_lying_from_hour(int hour) {
  bool night = (hour >= RTW_LYING_NIGHT_START_HOUR || hour < RTW_LYING_NIGHT_END_HOUR);
  rtw_detector_set_lying_view(&s_rtw, night);
}

static void rtw_sync_lying_from_clock(void) {
  time_t now = time(NULL);
  struct tm *tmv = localtime(&now);
  if (tmv) rtw_update_lying_from_hour(tmv->tm_hour);
}

static void cancel_detail_exit_timer(void) {
  if (s_detail_exit_timer) {
    app_timer_cancel(s_detail_exit_timer);
    s_detail_exit_timer = NULL;
  }
}

static void detail_auto_exit_cb(void *data) {
  (void)data;
  s_detail_exit_timer = NULL;
  if (!s_accel_subscribed) return; // deep-sleep pause: pose unknown
  if (is_viewing_pose()) return;
  if (window_stack_get_top_window() == s_detail_win) {
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DETAIL auto_exit reason=away_5s");
    s_auto_exiting_detail = true;
    window_stack_pop(true);
  }
}

static void sync_detail_auto_exit(const char *reason) {
  if (window_stack_get_top_window() != s_detail_win) {
    cancel_detail_exit_timer();
    return;
  }
  if (!s_accel_subscribed) {
    if (s_detail_exit_timer) {
      cancel_detail_exit_timer();
      APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DETAIL exit_timer_pause reason=%s", reason);
    }
    return;
  }
  if (is_viewing_pose()) {
    if (s_detail_exit_timer) {
      cancel_detail_exit_timer();
      APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DETAIL exit_timer_reset reason=%s", reason);
    }
  } else {
    if (!s_detail_exit_timer) {
      s_detail_exit_timer = app_timer_register(DETAIL_AUTO_EXIT_MS, detail_auto_exit_cb, NULL);
      APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DETAIL exit_timer_arm ms=%d reason=%s",
              DETAIL_AUTO_EXIT_MS, reason);
    }
  }
}

static void on_gaze_enter(void) {
  cancel_away_timer();
  s_b_viewing = false;
  s_b_away_cnt = 0;
  sync_detail_auto_exit("gaze_view");
  if (s_anim_mode == ANIM_MODE_LOOKING && window_stack_get_top_window() == s_win) {
    start_anim_playing("gaze_view", false);
  }
}

static void on_gaze_leave(void) {
  // User actively lowered wrist away: drop any fallback interact window and freeze after ~1.5 s
  cancel_interact_timer();
  sync_detail_auto_exit("gaze_away");
  if (s_anim_playing && !s_away_timer) {
    s_away_timer = app_timer_register(GAZE_AWAY_FREEZE_MS, away_freeze_cb, NULL);
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_ANIM away_pending ms=%d ticks=%d",
            GAZE_AWAY_FREEZE_MS, s_phase_ticks);
  }
}

static void apply_anim_mode_policy(void) {
  if (s_anim_mode == ANIM_MODE_OFF) {
    freeze_animation("mode_off");
    return;
  }
  if (s_gaze_viewing && window_stack_get_top_window() == s_win) {
    start_anim_playing("mode_on", true);
  } else {
    freeze_animation("mode_idle");
  }
}

static void minute_tick_cb(struct tm *tick_time, TimeUnits units_changed) {
  (void)units_changed;
  if (tick_time) rtw_update_lying_from_hour(tick_time->tm_hour);
  // Redraws one static frame when frozen without starting any animation timer
  if (s_scene) layer_mark_dirty(s_scene);
  if (s_detail_layer && window_stack_get_top_window() == s_detail_win) {
    layer_mark_dirty(s_detail_layer);
  }
}

static void on_app_focus(bool in_focus) {
  if (!in_focus) {
    freeze_animation("blur");
    return;
  }
  mark_user_interaction(0);
  if (s_anim_mode == ANIM_MODE_LOOKING && window_stack_get_top_window() == s_win) {
    trigger_interact_window("focus");
  }
}

static void toggle_detail_page(const char *src) {
  mark_user_interaction(0);
  if (window_stack_get_top_window() == s_detail_win) {
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_GESTURE toggle src=%s action=close_detail", src);
    window_stack_pop(true);
  } else {
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_GESTURE toggle src=%s action=open_detail", src);
    window_stack_push(s_detail_win, true);
  }
}

static bool toggle_in_cooldown(uint64_t ts_ms) {
  if (s_last_toggle_ms == 0) return false;
  if (ts_ms <= s_last_toggle_ms) return true;
  return (ts_ms - s_last_toggle_ms) < TOGGLE_COOLDOWN_MS;
}

static void bezel_reset_state(void) {
  s_bh_head = 0;
  s_bh_count = 0;
  memset(&s_bezel_cand, 0, sizeof(s_bezel_cand));
}

static int vec_angle_x10_d(double ax, double ay, double az,
                           double bx, double by, double bz);

static int rb_nearest_rest_dist_x10(double x, double y, double z, bool excl_hanging);

// v0.1.33 D2: dual-manifold viewing zone (pose-only part; M2 fire also requires max_deg >= 35 deg)
static bool rb_in_view_manifold(double x, double y, double z) {
  // Manifold 1: face-up / semi-reclined chest viewing
  if (z <= (double)WRB_CHEST_Z_MAX && y <= (double)WRB_VIEW_Y_MAX) return true;
  // Manifold 2: supine eye-level viewing (arm raised overhead, face toward eyes)
  if (y <= (double)WRB_M2_Y_MAX && z >= (double)WRB_CHEST_Z_MAX && z <= (double)WRB_M2_Z_MAX &&
      fabs(x) <= (double)WRB_M2_X_ABS) return true;
  return false;
}

static bool rb_is_chest_anchor(void) {
  return s_rb_bz <= WRB_CHEST_Z_MAX;
}

static bool rb_is_hanging_anchor(void) {
  return s_rb_by >= WRB_HANG_Y_MIN;
}

static int rb_ctx_raise_deg_x10(void) {
  if (rb_is_chest_anchor()) return WRB_CHEST_RAISE_X10;
  return wrb_raise_deg_x10();
}

static int rb_ctx_st1_n(void) {
  return rb_is_chest_anchor() ? WRB_CHEST_ST1_N : WRB_RAISE_WINDOW_N;
}

static void rb_sync_diag_snap(void) {
  s_pb_diag_snap.valid = 1;
  s_pb_diag_snap.b_valid = s_rb_valid ? 1 : 0;
  s_pb_diag_snap.bx = (int16_t)s_rb_bx;
  s_pb_diag_snap.by = (int16_t)s_rb_by;
  s_pb_diag_snap.bz = (int16_t)s_rb_bz;
  // v0.1.33 D5: rate/span/ring telemetry snapshot
  s_pb_diag_snap.rate = (uint8_t)(s_rb_peak_rate_x10 > 255 ? 255 : s_rb_peak_rate_x10);
  s_pb_diag_snap.sp200 = (uint8_t)(s_rb_min_span_x10 > 255 ? 255 : s_rb_min_span_x10);
  s_pb_diag_snap.rest_n = (uint8_t)s_rb_rest_n;
  int nd = 9999;
  if (s_rb_pose_n > 0) {
    int j1 = (s_rb_pose_idx - 1 + WRB_POSE_RING_N) % WRB_POSE_RING_N;
    nd = rb_nearest_rest_dist_x10((double)s_rb_pose_x[j1], (double)s_rb_pose_y[j1],
                                  (double)s_rb_pose_z[j1], false);
  }
  s_pb_diag_snap.near_d10 = (uint8_t)(nd > 180 ? 180 : nd);
  for (int k = 0; k < WRB_REST_ANCH_K; k++) {
    if (k < s_rb_rest_n) {
      s_pb_diag_snap.ring_x[k] = s_rb_rest_x[k];
      s_pb_diag_snap.ring_y[k] = s_rb_rest_y[k];
      s_pb_diag_snap.ring_z[k] = s_rb_rest_z[k];
      uint64_t age_ms = (s_rb_cur_ms >= s_rb_rest_ms[k]) ? (s_rb_cur_ms - s_rb_rest_ms[k]) : 0;
      s_pb_diag_snap.ring_age[k] = (uint8_t)((age_ms / 1000ULL) > 255ULL ? 255ULL : (age_ms / 1000ULL));
    } else {
      s_pb_diag_snap.ring_x[k] = 0;
      s_pb_diag_snap.ring_y[k] = 0;
      s_pb_diag_snap.ring_z[k] = 0;
      s_pb_diag_snap.ring_age[k] = 0;
    }
  }
}

static void rb_record_rest_anchor(int16_t x, int16_t y, int16_t z, uint64_t sample64) {
  bool distinct = true;
  if (s_rb_rest_n > 0) {
    int last = s_rb_rest_n - 1;
    int d10 = vec_angle_x10_d((double)s_rb_rest_x[last], (double)s_rb_rest_y[last], (double)s_rb_rest_z[last],
                              (double)x, (double)y, (double)z);
    if (d10 <= 80) {
      s_rb_rest_x[last] = x; s_rb_rest_y[last] = y; s_rb_rest_z[last] = z;
      s_rb_rest_ms[last] = sample64;
      distinct = false;
    }
  }
  if (distinct) {
    if (s_rb_rest_n < WRB_REST_ANCH_K) {
      s_rb_rest_x[s_rb_rest_n] = x; s_rb_rest_y[s_rb_rest_n] = y; s_rb_rest_z[s_rb_rest_n] = z;
      s_rb_rest_ms[s_rb_rest_n] = sample64;
      s_rb_rest_n++;
    } else {
      for (int k = 0; k < WRB_REST_ANCH_K - 1; k++) {
        s_rb_rest_x[k] = s_rb_rest_x[k + 1];
        s_rb_rest_y[k] = s_rb_rest_y[k + 1];
        s_rb_rest_z[k] = s_rb_rest_z[k + 1];
        s_rb_rest_ms[k] = s_rb_rest_ms[k + 1];
      }
      s_rb_rest_x[WRB_REST_ANCH_K - 1] = x;
      s_rb_rest_y[WRB_REST_ANCH_K - 1] = y;
      s_rb_rest_z[WRB_REST_ANCH_K - 1] = z;
      s_rb_rest_ms[WRB_REST_ANCH_K - 1] = sample64;
    }
  }
  rb_sync_diag_snap();
  if (distinct || s_rb_last_refill_ms == 0 || sample64 > s_rb_last_refill_ms + 3000ULL) {
    s_rb_last_refill_ms = sample64;
    diag_upload_enqueue(DIAG_UP_REFILL, 1, 0, 0, x, y, z);
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_LIGHT path_b_refill valid=%d x=%d y=%d z=%d n=%d",
            s_rb_valid ? 1 : 0, (int)x, (int)y, (int)z, s_rb_rest_n);
  }
}

// v0.1.33 D1/A5: nearest distance to rest anchors; the MAIN BASELINE is ALWAYS part of
// the check set (closes the ring-vs-baseline blind spot). excl_hanging skips vertical
// hanging-arm anchors (x >= 600 && |z| < 350) per D1 (replaces the fragile |z|>=700 switch).
static int rb_nearest_rest_dist_x10(double x, double y, double z, bool excl_hanging) {
  int best = 9999;
  for (int k = 0; k < s_rb_rest_n; k++) {
    if (excl_hanging && (s_rb_rest_x[k] >= 600 && abs((int)s_rb_rest_z[k]) < 350)) continue;
    int d10 = vec_angle_x10_d((double)s_rb_rest_x[k], (double)s_rb_rest_y[k], (double)s_rb_rest_z[k],
                              x, y, z);
    if (d10 < best) best = d10;
  }
  if (s_rb_valid && !(excl_hanging && (s_rb_bx >= 600 && abs((int)s_rb_bz) < 350))) {
    int d10 = vec_angle_x10_d((double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz, x, y, z);
    if (d10 < best) best = d10;
  }
  return best;
}

// v0.1.33 D3/A5: 800 ms pose EMA ring helpers (updated every Path B tick)
static void rb_pose_ring_push(int32_t fx, int32_t fy, int32_t fz) {
  s_rb_pose_x[s_rb_pose_idx] = (int16_t)fx;
  s_rb_pose_y[s_rb_pose_idx] = (int16_t)fy;
  s_rb_pose_z[s_rb_pose_idx] = (int16_t)fz;
  s_rb_pose_idx = (s_rb_pose_idx + 1) % WRB_POSE_RING_N;
  if (s_rb_pose_n < WRB_POSE_RING_N) s_rb_pose_n++;
}

// D3 dynamic idle move: angle between current pose and the pose 400 ms (20 samples) ago.
static int rb_idle_move_x10(void) {
  if (s_rb_pose_n < 20) return 0;
  int j1 = (s_rb_pose_idx - 1 + WRB_POSE_RING_N) % WRB_POSE_RING_N;
  int j20 = (s_rb_pose_idx - 20 + WRB_POSE_RING_N) % WRB_POSE_RING_N;
  return vec_angle_x10_d((double)s_rb_pose_x[j1], (double)s_rb_pose_y[j1], (double)s_rb_pose_z[j1],
                         (double)s_rb_pose_x[j20], (double)s_rb_pose_y[j20], (double)s_rb_pose_z[j20]);
}

// A5 settle-verify: max angular displacement across the last 800 ms vs the current pose.
static bool rb_pose_settle_ok(void) {
  if (s_rb_pose_n < WRB_POSE_RING_N) return false;
  int j1 = (s_rb_pose_idx - 1 + WRB_POSE_RING_N) % WRB_POSE_RING_N;
  int maxd = 0;
  for (int k = 0; k < WRB_POSE_RING_N; k++) {
    int d10 = vec_angle_x10_d((double)s_rb_pose_x[k], (double)s_rb_pose_y[k], (double)s_rb_pose_z[k],
                              (double)s_rb_pose_x[j1], (double)s_rb_pose_y[j1], (double)s_rb_pose_z[j1]);
    if (d10 > maxd) maxd = d10;
  }
  return maxd < (int)WRB_IDLE_STILL_X10;
}

// D3: after st1_exp/slow vetoes, if truly stationary for 400 ms and not near the last light,
// re-anchor the baseline to the current pose immediately (kills the 17:29 stale-anchor loop).
static void rb_static_reanchor_if_still(uint64_t sample64) {
  if (s_rb_pose_n < 20) return;
  if (rb_idle_move_x10() >= (int)WRB_IDLE_STILL_X10) return;
  int j1 = (s_rb_pose_idx - 1 + WRB_POSE_RING_N) % WRB_POSE_RING_N;
  bool near_last = s_rb_has_last_trig &&
    (vec_angle_x10_d((double)s_rb_last_tx, (double)s_rb_last_ty, (double)s_rb_last_tz,
                     (double)s_rb_pose_x[j1], (double)s_rb_pose_y[j1], (double)s_rb_pose_z[j1])
     < WRB_M2_VIEW_GUARD_X10);
  if (near_last) return;
  s_rb_bx = (int32_t)s_rb_pose_x[j1];
  s_rb_by = (int32_t)s_rb_pose_y[j1];
  s_rb_bz = (int32_t)s_rb_pose_z[j1];
  s_rb_valid = true;
  rb_record_rest_anchor((int16_t)s_rb_bx, (int16_t)s_rb_by, (int16_t)s_rb_bz, sample64);
  APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_LIGHT path_b_static_reanchor x=%d y=%d z=%d",
          (int)s_rb_bx, (int)s_rb_by, (int)s_rb_bz);
}

// v0.1.33 D1/A2: Path A return-to-rest veto with return-leg signature.
// Veto only when the END pose is within 20 deg of a rest anchor AND the attempt
// swung >= 10 deg away from that anchor before coming back (apex-end gap).
static bool rb_a_return_veto(double fx, double fy, double fz) {
  // Find nearest rest anchor excluding vertical hanging-arm anchors (D1: no |z|>=700 switch)
  int best = 9999;
  double ax = 0.0, ay = 0.0, az = 0.0;
  bool have = false;
  for (int k = 0; k < s_rb_rest_n; k++) {
    if (s_rb_rest_x[k] >= 600 && abs((int)s_rb_rest_z[k]) < 350) continue;
    int d10 = vec_angle_x10_d((double)s_rb_rest_x[k], (double)s_rb_rest_y[k], (double)s_rb_rest_z[k],
                              fx, fy, fz);
    if (d10 < best) {
      best = d10;
      ax = (double)s_rb_rest_x[k]; ay = (double)s_rb_rest_y[k]; az = (double)s_rb_rest_z[k];
      have = true;
    }
  }
  if (s_rb_valid && !(s_rb_bx >= 600 && abs((int)s_rb_bz) < 350)) {
    int d10 = vec_angle_x10_d((double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz, fx, fy, fz);
    if (d10 < best) {
      best = d10;
      ax = (double)s_rb_bx; ay = (double)s_rb_by; az = (double)s_rb_bz;
      have = true;
    }
  }
  if (!have || best > (int)WRB_REST_VETO_X10) return false;
  // apex = max distance to that anchor across the A 600 ms EMA ring + the current pose
  int apex = best;
  for (int k = 0; k < s_pa_ring_n; k++) {
    int d10 = vec_angle_x10_d(ax, ay, az,
                              (double)s_pa_ring_x[k], (double)s_pa_ring_y[k], (double)s_pa_ring_z[k]);
    if (d10 > apex) apex = d10;
  }
  return (apex - best) >= (int)WRB_REST_RETURN_GAP_X10;
}

static void rb_update_rate(int th_x10) {
  if (s_rb_rate_n < WRB_RATE_HIST_N) {
    s_rb_rate_hist[s_rb_rate_n++] = (int16_t)th_x10;
  } else {
    for (int k = 0; k < WRB_RATE_HIST_N - 1; k++) {
      s_rb_rate_hist[k] = s_rb_rate_hist[k + 1];
    }
    s_rb_rate_hist[WRB_RATE_HIST_N - 1] = (int16_t)th_x10;
  }
  if (s_rb_rate_n >= 6) {
    int n_int = s_rb_rate_n - 1;
    int delta = (int)s_rb_rate_hist[s_rb_rate_n - 1] - (int)s_rb_rate_hist[0];
    int rate_200 = (delta * 10) / n_int;
    if (rate_200 > s_rb_peak_rate_x10) s_rb_peak_rate_x10 = rate_200;
  }
}

static void rb_reset_confirm(void) {
  s_rb_stage = RB_STAGE_IDLE;
  s_rb_wait_n = 0;
  s_rb_ex = 0.0; s_rb_ey = 0.0; s_rb_ez = 0.0;
  s_rb_px = 0.0; s_rb_py = 0.0; s_rb_pz = 0.0;
  s_rb_delay_n = 0;
  s_rb_plat_idx = 0;
  s_rb_plat_n = 0;
  s_rb_max_deg_x10 = 0;
  s_rb_motion_end_ms = 0;
  s_rb_conf_n = 0;
  s_rb_conf_sumsq = 0;
  s_rb_rate_n = 0;
  s_rb_peak_rate_x10 = 0;
  s_rb_prog_max_x10 = 0;
  s_rb_prog_n = 0;
  s_rb_tot_n = 0;
  s_rb_was_extended = false;
  s_rb_min_span_x10 = 0;
}

static void rb_cancel_and_reanchor(uint64_t sample64, int drift_x10, const char *from_stage,
                                   int16_t x, int16_t y, int16_t z) {
  // Hand moved > 10 deg away from plateau: cancel attempt & report telemetry.
  // v0.1.32 M2 anti-deadlock guard: NEVER re-anchor onto a pose inside VIEW_ZONE_B
  // or within 20 deg of last trigger pose (preserve existing resting anchor instead!).
  int32_t new_bx = (int32_t)(s_rb_px + (s_rb_px >= 0 ? 0.5 : -0.5));
  int32_t new_by = (int32_t)(s_rb_py + (s_rb_py >= 0 ? 0.5 : -0.5));
  int32_t new_bz = (int32_t)(s_rb_pz + (s_rb_pz >= 0 ? 0.5 : -0.5));
  double cur_ex = s_rb_ex, cur_ey = s_rb_ey, cur_ez = s_rb_ez;
  bool near_last = s_rb_has_last_trig &&
                   (vec_angle_x10_d((double)s_rb_last_tx, (double)s_rb_last_ty, (double)s_rb_last_tz,
                                    s_rb_px, s_rb_py, s_rb_pz) < WRB_M2_VIEW_GUARD_X10);
  bool can_reanchor = !rb_in_view_manifold(s_rb_px, s_rb_py, s_rb_pz) && !near_last;
  int max_deg = (s_rb_max_deg_x10 + 5) / 10;
  rb_sync_diag_snap();
  diag_upload_enqueue(DIAG_UP_VETO, 1, DIAG_VETO_CANCEL_DRIFT, (uint8_t)(max_deg > 180 ? 180 : max_deg), x, y, z);
  rb_reset_confirm();
  if (can_reanchor) {
    s_rb_bx = new_bx; s_rb_by = new_by; s_rb_bz = new_bz;
    s_rb_valid = true;
    rb_record_rest_anchor((int16_t)new_bx, (int16_t)new_by, (int16_t)new_bz, sample64);
  }
  s_rb_still = 0;
  if (s_rb_valid) {
    s_rb_stage = RB_STAGE_ROTATE;
    s_rb_start_ms = sample64;
    s_rb_ex = cur_ex; s_rb_ey = cur_ey; s_rb_ez = cur_ez;
    int th0 = vec_angle_x10_d(s_rb_ex, s_rb_ey, s_rb_ez,
                              (double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz);
    s_rb_max_deg_x10 = th0;
    rb_update_rate(th0);
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_LIGHT path_b_%s_cancel sens=%d drift10=%d reanch=%d",
          from_stage, s_raise_sens, drift_x10, can_reanchor ? 1 : 0);
}

static void pa_reset_attempt_diag(void) {
  s_pa_post_idx = 0;
  s_pa_post_n = 0;
  s_pa_hold_dip = 0;
  s_pa_has_first_entry = false;
  s_pa_re_drift = 0;
  s_pa_re_adev = 0;
  s_pa_re_both = 0;
  s_pa_hold_dip_tot = 0;
  s_pa_gait_hold_hit = 0;
}

static void smart_raise_reset(void) {
  s_pa_armed = false;
  s_pa_settle = 0;
  s_pa_confirm = 0;
  s_pa_conf_grace = 0;
  s_pa_rx = 0; s_pa_ry = 0; s_pa_rz = 0;
  s_pa_anchor_ms = 0;
  s_pa_in_cone = false;
  s_pa_entry_ms = 0;
  s_pa_has_ema = false;
  s_pa_ex = 0.0; s_pa_ey = 0.0; s_pa_ez = 0.0;
  s_pa_ring_idx = 0;
  s_pa_ring_n = 0;
  pa_reset_attempt_diag();
  s_rb_valid = false;
  s_rb_bx = 0; s_rb_by = 0; s_rb_bz = 0;
  s_rb_still = 0;
  s_rb_wx = 0; s_rb_wy = 0; s_rb_wz = 0;
  s_rb_start_ms = 0;
  s_rb_post_fire_hold = false;
  s_rb_post_fire_away = 0;
  s_rb_has_last_trig = false;
  s_rb_last_tx = 0; s_rb_last_ty = 0; s_rb_last_tz = 0;
  s_rb_rest_n = 0;
  s_rb_last_refill_ms = 0;
  s_pb_diag_snap.valid = 0;
  rb_reset_confirm();
  memset(s_rb_conf_d2, 0, sizeof(s_rb_conf_d2));
  // Path R (RTW rev 15) reset; Normal -> 420 mg / 3, Aggressive -> 330 mg / 3
  unsigned rtw_lvl = (s_raise_sens == 2) ? RTW_SENSITIVITY_HIGH : RTW_SENSITIVITY_NORMAL;
  rtw_detector_init(&s_rtw, RTW_SENSITIVITY_CONFIRM_SAMPLES(rtw_lvl),
                    RTW_SENSITIVITY_ROTATION_MG(rtw_lvl));
  rtw_detector_set_view_angle(&s_rtw, RTW_VIEW_ANGLE_STANDARD);
  rtw_sync_lying_from_clock();
  s_rtw_decim = 1;
  s_rtw_attempt_vetoed = false;
  s_light_owned = false;
  s_pr_diag_snap.valid = 0;
}

static bool smart_light_can_fire(uint64_t ts_ms) {
  if (s_last_light_ms == 0) return true;
  if (ts_ms <= s_last_light_ms) {
    if ((s_last_light_ms - ts_ms) > 10000ULL) {
      s_last_light_ms = 0;
      return true;
    }
    return false;
  }
  return (ts_ms - s_last_light_ms) > (uint64_t)wr_cooldown_ms();
}

static void bezel_hist_push(int16_t x, int16_t y, int16_t z) {
  s_bh_x[s_bh_head] = x;
  s_bh_y[s_bh_head] = y;
  s_bh_z[s_bh_head] = z;
  s_bh_head = (s_bh_head + 1) % BEZEL_HIST_LEN;
  if (s_bh_count < BEZEL_HIST_LEN) s_bh_count++;
}

// Average history samples at back-offsets [off_start .. off_end] (1 = most recent).
static bool bezel_hist_avg(int off_start, int off_end,
                           int32_t *ox, int32_t *oy, int32_t *oz) {
  if (s_bh_count <= 0) return false;
  if (off_end > s_bh_count) {
    int shift = off_end - s_bh_count;
    off_end -= shift;
    off_start -= shift;
  }
  if (off_start < 1) off_start = 1;
  if (off_end < off_start) off_end = off_start;

  int32_t sx = 0, sy = 0, sz = 0;
  int n = 0;
  for (int off = off_start; off <= off_end && off <= s_bh_count; off++) {
    int idx = (s_bh_head - off + BEZEL_HIST_LEN) % BEZEL_HIST_LEN;
    sx += s_bh_x[idx];
    sy += s_bh_y[idx];
    sz += s_bh_z[idx];
    n++;
  }
  if (n == 0) return false;
  *ox = sx / n;
  *oy = sy / n;
  *oz = sz / n;
  return true;
}

static double vec_cos_angle(int32_t ax, int32_t ay, int32_t az,
                            int32_t bx, int32_t by, int32_t bz) {
  double da = (double)ax * (double)ax + (double)ay * (double)ay + (double)az * (double)az;
  double db = (double)bx * (double)bx + (double)by * (double)by + (double)bz * (double)bz;
  if (da < 1.0 || db < 1.0) return 0.0;
  double dot = (double)ax * (double)bx + (double)ay * (double)by + (double)az * (double)bz;
  return dot / sqrt(da * db);
}

static int vec_angle_x10_d(double ax, double ay, double az,
                           double bx, double by, double bz) {
  double da = ax * ax + ay * ay + az * az;
  double db = bx * bx + by * by + bz * bz;
  if (da < 1.0 || db < 1.0) return 0;
  double c = (ax * bx + ay * by + az * bz) / sqrt(da * db);
  if (c > 1.0) c = 1.0;
  if (c < -1.0) c = -1.0;
  return (int)(acos(c) * (1800.0 / M_PI) + 0.5);
}

static void register_bezel_tap(uint64_t ts_ms, uint64_t onset_ms, const char *src) {
  if (toggle_in_cooldown(ts_ms)) return;

  // Defense 3 (v0.1.18): only allow OPENING the detail page if watch is in
  // viewing pose now OR was in viewing pose within 1500 ms before tap onset.
  if (window_stack_get_top_window() != s_detail_win) {
    bool pose_ok = is_viewing_pose();
    bool grace_ok = (s_last_view_ms > 0 && onset_ms >= s_last_view_ms &&
                     (onset_ms - s_last_view_ms) <= TAP_VIEW_GRACE_MS);
    if (!pose_ok && !grace_ok) {
      long age_ms = (s_last_view_ms > 0 && onset_ms >= s_last_view_ms)
                      ? (long)(onset_ms - s_last_view_ms)
                      : -1L;
      APP_LOG(APP_LOG_LEVEL_INFO,
              "SOLUNAR_GESTURE tap_reject_pose src=%s view=%d bview=%d age_ms=%ld",
              src, s_gaze_viewing ? 1 : 0, s_b_viewing ? 1 : 0, age_ms);
      diag_upload_enqueue(DIAG_UP_TAP_REJECT, 0, DIAG_TAP_REJ_POSE, 0, 0, 0, 0);
      return;
    }
  }

  s_last_toggle_ms = ts_ms;
  mark_user_interaction(ts_ms);
  diag_upload_enqueue(DIAG_UP_TAP_OK, 0, 0, 0, 0, 0, 0);
  toggle_detail_page(src);
}

// Single Smart Raise Light arbitration point (v0.1.20; extended for Path R in v0.1.35):
// Path A (path=0), Path B (path=1), and Path R (path=2) submit trigger candidates here.
// Enforces global cooldown (s_last_light_ms / wr_cooldown_ms()), consumes competing
// in-flight state, latches unified RTW_VIEWING in Normal/Aggressive, and fires once.
static bool try_fire_smart_light(int path, uint64_t sample64,
                                 int16_t x, int16_t y, int16_t z, int meta) {
  if (!smart_light_can_fire(sample64)) {
    if (path == 1) rb_sync_diag_snap();
    diag_upload_enqueue(DIAG_UP_VETO, (uint8_t)path, DIAG_VETO_COOLDOWN, 0, x, y, z);
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_LIGHT cooldown_skip path=%c sens=%d",
            diag_path_char((uint8_t)path), s_raise_sens);
    return false;
  }

  s_last_light_ms = sample64;
  s_pa_armed = false;
  s_pa_settle = 0;
  s_pa_confirm = 0;
  s_pa_conf_grace = 0;
  s_pa_in_cone = false;
  pa_reset_attempt_diag();
  rb_reset_confirm();
  s_rb_still = 0;
  // v0.1.32 P0a: do NOT disarm s_rb_valid on trigger (preserve resting anchor for consecutive raises);
  // latch s_rb_post_fire_hold so staying at the trigger pose never double-triggers after cooldown.
  s_rb_post_fire_hold = true;
  s_rb_post_fire_away = 0;
  s_rb_has_last_trig = true;
  s_rb_last_tx = x; s_rb_last_ty = y; s_rb_last_tz = z;
  rb_sync_diag_snap();

  // v0.1.35: Unified VIEWING latch & light ownership for controlled lower-off (Normal/Aggressive only).
  // Conservative (s_raise_sens == 0) remains byte-for-byte identical to v0.1.33.
  if (s_raise_sens > 0) {
    s_light_owned = true;
    s_light_owned_ms = s_rtw_clock_ms;
    s_light_owned_path = (uint8_t)path;
    if (path != 2) {
      rtw_detector_enter_viewing(&s_rtw, s_rtw_clock_ms);
    }
  }

  uint8_t pr_box = s_pr_diag_snap.box;
  uint16_t pr_rot = s_pr_diag_snap.rot_mg;
  uint16_t pr_v2r = s_pr_diag_snap.v2r_ms;
  diag_record_light(path, x, y, z);
  light_enable_interaction();
  if (path == 0) {
    APP_LOG(APP_LOG_LEVEL_INFO,
            "SOLUNAR_LIGHT trigger path=A sens=%d z=%d cos1000=%d",
            s_raise_sens, (int)z, meta);
  } else if (path == 1) {
    APP_LOG(APP_LOG_LEVEL_INFO,
            "SOLUNAR_LIGHT trigger path=B sens=%d sumsq=%d",
            s_raise_sens, meta);
  } else {
    APP_LOG(APP_LOG_LEVEL_INFO,
            "SOLUNAR_LIGHT trigger path=R sens=%d box=%s rot_mg=%u v2r_ms=%u",
            s_raise_sens, rtw_box_name(pr_box), (unsigned)pr_rot, (unsigned)pr_v2r);
  }
  return true;
}

// Dual-path Smart Raise Light step (Suunto Core Like v0.9.28 + v0.1.19/0.1.20 tuning).
// Returns 0 (no trigger), 1 (Path A lit), or 2 (Path B lit).
static int step_smart_raise_light(int16_t x, int16_t y, int16_t z,
                                  int wj, uint64_t sample64) {
  if (!s_smart_light) return 0;

  int lit_path = 0;

  // L1 second difference for Path B Stage 3 hand-tremor & dead-still veto
  int d2 = 0;
  if (s_accel_has_prev2) {
    d2 = abs((int)x - 2 * (int)s_prev_x + (int)s_prev2_x) +
         abs((int)y - 2 * (int)s_prev_y + (int)s_prev2_y) +
         abs((int)z - 2 * (int)s_prev_z + (int)s_prev2_z);
  }

  // ---- Path A: 2-sample FIR crisp track + post-entry gait hold + stride-canceling early-exit (v0.1.30) ----
  s_pa_ticks++;
  diag_raw_push(x, y, z);
  // 2-sample FIR average cancels 25-50 Hz road buzz with zero exponential tail lag.
  int32_t pa_fx = ((int32_t)x + (int32_t)s_prev_x) / 2;
  int32_t pa_fy = ((int32_t)y + (int32_t)s_prev_y) / 2;
  int32_t pa_fz = ((int32_t)z + (int32_t)s_prev_z) / 2;
  if (!s_pa_has_ema) {
    s_pa_ex = (double)x; s_pa_ey = (double)y; s_pa_ez = (double)z;
    s_pa_has_ema = true;
  } else {
    s_pa_ex = WRA_EMA_ALPHA * (double)x + (1.0 - WRA_EMA_ALPHA) * s_pa_ex;
    s_pa_ey = WRA_EMA_ALPHA * (double)y + (1.0 - WRA_EMA_ALPHA) * s_pa_ey;
    s_pa_ez = WRA_EMA_ALPHA * (double)z + (1.0 - WRA_EMA_ALPHA) * s_pa_ez;
  }
  s_pa_ring_x[s_pa_ring_idx] = (int16_t)round_i(s_pa_ex);
  s_pa_ring_y[s_pa_ring_idx] = (int16_t)round_i(s_pa_ey);
  s_pa_ring_z[s_pa_ring_idx] = (int16_t)round_i(s_pa_ez);
  s_pa_ring_idx = (s_pa_ring_idx + 1) % WRA_SETTLED_RING;
  if (s_pa_ring_n < WRA_SETTLED_RING) s_pa_ring_n++;

  double pa_cos = vec_cos_angle(pa_fx, pa_fy, pa_fz, WRA_STD_X, WRA_STD_Y, WRA_STD_Z);
  if (s_pa_confirm > 0) {
    // Compute max EMA displacement across last 160 ms (WRA_CRISP_WIN=9) relative to window start
    int max_disp_x10 = 999;
    if (s_pa_ring_n >= WRA_CRISP_WIN) {
      int base = (s_pa_ring_idx - WRA_CRISP_WIN + WRA_SETTLED_RING) % WRA_SETTLED_RING;
      double bx = (double)s_pa_ring_x[base], by = (double)s_pa_ring_y[base], bz = (double)s_pa_ring_z[base];
      max_disp_x10 = 0;
      for (int k = 1; k < WRA_CRISP_WIN; k++) {
        int j = (base + k) % WRA_SETTLED_RING;
        int d10 = vec_angle_x10_d(bx, by, bz,
                                  (double)s_pa_ring_x[j], (double)s_pa_ring_y[j], (double)s_pa_ring_z[j]);
        if (d10 > max_disp_x10) max_disp_x10 = d10;
      }
    }
    // Confirmation window: allow brief (<= 200 ms) rim-bounce grace while still > exit_cos;
    // dropping past exit_cos or exceeding grace fires transit veto immediately.
    if (pa_cos < wra_confirm_cos()) {
      s_pa_conf_grace++;
      if (pa_cos <= wra_exit_cos() || s_pa_conf_grace > WRA_CONFIRM_GRACE_N) {
        int conf_n = s_pa_confirm;
        s_pa_confirm = 0;
        s_pa_conf_grace = 0;
        s_pa_settle = 0;
        s_pa_in_cone = false;
        pa_reset_attempt_diag();
        s_pa_armed = (pa_cos <= wra_exit_cos());
        diag_record_veto(0, DIAG_VETO_TRANSIT, x, y, z, 0);
        APP_LOG(APP_LOG_LEVEL_INFO,
                "SOLUNAR_LIGHT path_a_transit_veto sens=%d n=%d disp10=%d x=%d y=%d z=%d",
                s_raise_sens, conf_n, max_disp_x10, (int)x, (int)y, (int)z);
      }
    } else {
      s_pa_conf_grace = 0;
      int conf_elapsed = s_pa_confirm;
      s_pa_confirm++;
      bool early_crisp = (conf_elapsed >= WRA_CONFIRM_MIN_N) &&
                         (s_pa_ring_n >= WRA_CRISP_WIN) &&
                         (max_disp_x10 < WRA_SETTLED_MAX_X10);
      bool early_gait = false;
      int gait_disp_x10 = 999;
      if (!early_crisp && conf_elapsed >= WRA_GAIT_CONF_MIN) {
        // v0.1.31 R2b dual-window stride-canceling overlapping means ({360 ms, 480 ms}, each shifted 120 ms):
        // 360 ms (18+6=24 samples) flushes pre-raise M1 transient 120 ms earlier & fits faster cadences;
        // 480 ms (24+6=30 samples) cancels ~2 Hz stride. Both enforce <2.5 deg total & <=0.9 deg outward radial.
        static const int k_stride_wins[2] = { 18, 24 };
        const int shift_n = 6; // 120 ms shift
        for (int wi = 0; wi < 2 && !early_gait; wi++) {
          int stride_n = k_stride_wins[wi];
          int need_n = stride_n + shift_n;
          if (s_pa_ring_n < need_n) continue;
          int32_t m1x = 0, m1y = 0, m1z = 0, m2x = 0, m2y = 0, m2z = 0;
          for (int k = 0; k < stride_n; k++) {
            int j1 = (s_pa_ring_idx - need_n + k + WRA_SETTLED_RING) % WRA_SETTLED_RING;
            int j2 = (s_pa_ring_idx - stride_n + k + WRA_SETTLED_RING) % WRA_SETTLED_RING;
            m1x += s_pa_ring_x[j1]; m1y += s_pa_ring_y[j1]; m1z += s_pa_ring_z[j1];
            m2x += s_pa_ring_x[j2]; m2y += s_pa_ring_y[j2]; m2z += s_pa_ring_z[j2];
          }
          m1x /= stride_n; m1y /= stride_n; m1z /= stride_n;
          m2x /= stride_n; m2y /= stride_n; m2z /= stride_n;
          if (vec_cos_angle(m1x, m1y, m1z, WRA_STD_X, WRA_STD_Y, WRA_STD_Z) >= wra_enter_cos() &&
              vec_cos_angle(m2x, m2y, m2z, WRA_STD_X, WRA_STD_Y, WRA_STD_Z) >= wra_enter_cos()) {
            int gd = vec_angle_x10_d((double)m1x, (double)m1y, (double)m1z,
                                     (double)m2x, (double)m2y, (double)m2z);
            int rad_m1 = vec_angle_x10_d((double)m1x, (double)m1y, (double)m1z,
                                         (double)WRA_STD_X, (double)WRA_STD_Y, (double)WRA_STD_Z);
            int rad_m2 = vec_angle_x10_d((double)m2x, (double)m2y, (double)m2z,
                                         (double)WRA_STD_X, (double)WRA_STD_Y, (double)WRA_STD_Z);
            if (gd < WRA_GAIT_MEAN_X10 && (rad_m2 - rad_m1) <= WRA_GAIT_RAD_STRIDE_X10) {
              gait_disp_x10 = gd;
              early_gait = true;
            }
          }
        }
      }
      bool full_ok = (conf_elapsed >= wra_confirm_samples());
      if (early_crisp || early_gait || full_ok) {
        // v0.1.30 review amendment Item 2: re-check pa_cos >= enter_cos at fire moment
        // (closes 29->38 deg rim-grace tunnel for >=45 deg/s descent / slow lowering).
        // v0.1.33 D1: also require pa_fy <= 0 at fire (lying y>0 rim poses blocked)
        if (pa_cos < wra_enter_cos() || pa_fy > WRA_MAX_Y_MG) {
          if (conf_elapsed >= wra_confirm_samples() + WRA_CONFIRM_GRACE_N) {
            int conf_n = conf_elapsed;
            s_pa_confirm = 0;
            s_pa_conf_grace = 0;
            s_pa_settle = 0;
            s_pa_in_cone = false;
            pa_reset_attempt_diag();
            s_pa_armed = false;
            diag_record_veto(0, DIAG_VETO_TRANSIT, x, y, z, 0);
            APP_LOG(APP_LOG_LEVEL_INFO,
                    "SOLUNAR_LIGHT path_a_transit_veto sens=%d n=%d disp10=%d x=%d y=%d z=%d",
                    s_raise_sens, conf_n, max_disp_x10, (int)x, (int)y, (int)z);
          }
        } else {
        uint64_t total_ms = (sample64 >= s_pa_anchor_ms) ? (sample64 - s_pa_anchor_ms) : 0;
        uint64_t entry_ms = (sample64 >= s_pa_entry_ms) ? (sample64 - s_pa_entry_ms) : 0;
        int early_mode = early_crisp ? 1 : (early_gait ? 2 : 0);
        int report_d10 = early_gait ? gait_disp_x10 : max_disp_x10;
        uint32_t real_ems = s_pa_has_first_entry ? ((s_pa_ticks - s_pa_first_entry_tick) * 20U) : 0U;
        if (real_ems > 65535U) real_ems = 65535U;
        s_pa_trig_snap.valid = 1;
        s_pa_trig_snap.ems = (uint16_t)real_ems;
        s_pa_trig_snap.re_drift = s_pa_re_drift;
        s_pa_trig_snap.re_adev = s_pa_re_adev;
        s_pa_trig_snap.re_both = s_pa_re_both;
        s_pa_trig_snap.hold_dip = s_pa_hold_dip_tot;
        s_pa_trig_snap.gait_hold = s_pa_gait_hold_hit;
        s_pa_trig_snap.early = (uint8_t)early_mode;
        s_pa_trig_snap.conf = (uint8_t)(conf_elapsed > 255 ? 255 : conf_elapsed);
        uint8_t log_rd = s_pa_re_drift, log_ra = s_pa_re_adev, log_rb = s_pa_re_both;
        uint8_t log_dip = s_pa_hold_dip_tot, log_gh = s_pa_gait_hold_hit;
        s_pa_confirm = 0;
        s_pa_conf_grace = 0;
        s_pa_settle = 0;
        s_pa_in_cone = false;
        s_pa_armed = false;
        // v0.1.33 D1/A2: P5 cross-path return-to-rest veto with return-leg signature on
        // lying Normal/Aggressive Path A (R4b untouched; main baseline included; hanging
        // anchors excluded; real raises exempt via >=10 deg apex-end gap):
        if (s_raise_sens > 0 &&
            rb_a_return_veto((double)pa_fx, (double)pa_fy, (double)pa_fz)) {
          s_pa_trig_snap.valid = 0;
          pa_reset_attempt_diag();
          diag_record_veto(0, DIAG_VETO_REST, x, y, z, 0);
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT path_a_rest_veto sens=%d x=%d y=%d z=%d",
                  s_raise_sens, (int)x, (int)y, (int)z);
        } else if (try_fire_smart_light(0, sample64, x, y, z, (int)(pa_cos * 1000.0))) {
          lit_path = 1;
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT path_a_delay ms=%lu ems=%lu hold=%d conf=%d early=%d disp10=%d",
                  (unsigned long)total_ms, (unsigned long)entry_ms,
                  wra_settle_samples(), conf_elapsed, early_mode, report_d10);
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT path_a_diag rms=%lu rd=%u ra=%u rb=%u dip=%u gh=%u",
                  (unsigned long)real_ems, (unsigned)log_rd, (unsigned)log_ra,
                  (unsigned)log_rb, (unsigned)log_dip, (unsigned)log_gh);
        } else {
          s_pa_trig_snap.valid = 0;
          pa_reset_attempt_diag();
        }
        }
      }
    }
  } else if (pa_cos <= wra_exit_cos()) {
    s_pa_armed = true;
    s_pa_settle = 0;
    s_pa_in_cone = false;
    pa_reset_attempt_diag();
  } else if (s_pa_armed && pa_fy <= WRA_MAX_Y_MG &&
             (pa_cos >= wra_enter_cos() ||
             (s_pa_settle > 0 && s_pa_hold_dip < WRA_HOLD_DIP_GRACE_N && pa_cos >= wra_confirm_cos()))) {
    // v0.1.33 D1: cone entry/continuation also requires pa_fy <= 0 (y>0 rim poses blocked)
    s_pa_hold_dip = 0;
    if (!s_pa_in_cone) {
      s_pa_in_cone = true;
      s_pa_entry_ms = sample64;
      s_pa_post_idx = 0;
      s_pa_post_n = 0;
      if (!s_pa_has_first_entry) {
        s_pa_has_first_entry = true;
        s_pa_first_entry_tick = s_pa_ticks;
      }
      diag_raw_trigger_capture();
    }
    s_pa_post_x[s_pa_post_idx] = x;
    s_pa_post_y[s_pa_post_idx] = y;
    s_pa_post_z[s_pa_post_idx] = z;
    s_pa_post_idx = (s_pa_post_idx + 1) % WRA_GAIT_HOLD_MIN_N;
    if (s_pa_post_n < WRA_GAIT_HOLD_MIN_N) s_pa_post_n++;

    if (s_pa_settle == 0) {
      s_pa_rx = (int16_t)pa_fx; s_pa_ry = (int16_t)pa_fy; s_pa_rz = (int16_t)pa_fz;
      s_pa_anchor_ms = sample64;
      s_pa_settle = 1;
    } else {
      int adev = abs((int)pa_fx - (int)s_pa_rx) +
                 abs((int)pa_fy - (int)s_pa_ry) +
                 abs((int)pa_fz - (int)s_pa_rz);
      double drift_cos = vec_cos_angle(s_pa_rx, s_pa_ry, s_pa_rz, pa_fx, pa_fy, pa_fz);
      bool bad_drift = (drift_cos < WRA_HOLD_DRIFT_COS);
      bool bad_adev = (adev > WRA_SETTLE_DEV);
      if (bad_drift || bad_adev) {
        if (bad_drift && bad_adev) { if (s_pa_re_both < 255) s_pa_re_both++; }
        else if (bad_adev) { if (s_pa_re_adev < 255) s_pa_re_adev++; }
        else { if (s_pa_re_drift < 255) s_pa_re_drift++; }
        // v0.1.30 PROP_1_POST_MEAN gait track: 3 x 100 ms post-entry non-monotonic/net-drift check
        bool gait_promoted = false;
        if (s_pa_post_n >= WRA_GAIT_HOLD_MIN_N) {
          int32_t ax = 0, ay = 0, az = 0, bx = 0, by = 0, bz = 0, cx = 0, cy = 0, cz = 0;
          int32_t sx = 0, sy = 0, sz = 0;
          for (int k = 0; k < WRA_GAIT_HOLD_MIN_N; k++) {
            int j = (s_pa_post_idx + k) % WRA_GAIT_HOLD_MIN_N;
            int16_t px = s_pa_post_x[j], py = s_pa_post_y[j], pz = s_pa_post_z[j];
            sx += px; sy += py; sz += pz;
            if (k < 5) { ax += px; ay += py; az += pz; }
            if (k >= 5 && k < 10) { bx += px; by += py; bz += pz; }
            if (k >= 9) { cx += px; cy += py; cz += pz; }
          }
          double mAx = ax / 5.0, mAy = ay / 5.0, mAz = az / 5.0;
          double mBx = bx / 5.0, mBy = by / 5.0, mBz = bz / 5.0;
          double mCx = cx / 5.0, mCy = cy / 5.0, mCz = cz / 5.0;
          double abx = mBx - mAx, aby = mBy - mAy, abz = mBz - mAz;
          double bcx = mCx - mBx, bcy = mCy - mBy, bcz = mCz - mBz;
          double dot_ab_bc = abx * bcx + aby * bcy + abz * bcz;
          int ang_ac = vec_angle_x10_d(mAx, mAy, mAz, mCx, mCy, mCz);
          // v0.1.30 review amendment Item 1: radial outward trend angle(mC, V_std) - angle(mA, V_std) <= 1.4 deg (<= 7.8 deg/s)
          int rad_a = vec_angle_x10_d(mAx, mAy, mAz, (double)WRA_STD_X, (double)WRA_STD_Y, (double)WRA_STD_Z);
          int rad_c = vec_angle_x10_d(mCx, mCy, mCz, (double)WRA_STD_X, (double)WRA_STD_Y, (double)WRA_STD_Z);
          if (vec_cos_angle(sx / WRA_GAIT_HOLD_MIN_N, sy / WRA_GAIT_HOLD_MIN_N, sz / WRA_GAIT_HOLD_MIN_N,
                            WRA_STD_X, WRA_STD_Y, WRA_STD_Z) >= wra_enter_cos() &&
              (dot_ab_bc <= 0.0 || ang_ac < WRA_GAIT_HOLD_NET_X10) &&
              (rad_c - rad_a) <= WRA_GAIT_RAD_T2_X10) {
            s_pa_settle = 0;
            s_pa_confirm = 1;
            s_pa_conf_grace = 0;
            s_pa_hold_dip = 0;
            s_pa_post_n = 0;
            s_pa_gait_hold_hit = 1;
            gait_promoted = true;
          }
        }
        if (!gait_promoted) {
          // Still moving on crisp FIR track and gait track not yet satisfied: re-anchor crisp hold
          s_pa_rx = (int16_t)pa_fx; s_pa_ry = (int16_t)pa_fy; s_pa_rz = (int16_t)pa_fz;
          s_pa_anchor_ms = sample64;
          s_pa_settle = 1;
        }
      } else if (++s_pa_settle >= wra_settle_samples()) {
        // Crisp FIR hold satisfied -> enter confirmation window
        s_pa_settle = 0;
        s_pa_confirm = 1;
        s_pa_conf_grace = 0;
        s_pa_hold_dip = 0;
        s_pa_post_n = 0;
      }
    }
  } else {
    // v0.1.31 C2 hold rim-dip resilience (only while > exit_cos):
    // <= 200 ms (10 ticks): pure freeze; 200-400 ms (11..20 ticks): clear post_n (Kimi watch-item A)
    // + soft settle decay (-2/tick down to 0, preventing <8 deg/s outward-creep ratcheting, Kimi watch-item B);
    // > 400 ms or <= exit_cos or settle decayed to 0: hard reset.
    if (s_pa_settle > 0 && pa_cos > wra_exit_cos() && s_pa_hold_dip < WRA_HOLD_DIP_DECAY_N) {
      if (s_pa_hold_dip >= WRA_HOLD_DIP_GRACE_N) {
        s_pa_post_n = 0; // avoid stitching post_buf across >200 ms dip
        if (s_pa_settle > 2) {
          s_pa_settle -= 2;
        } else {
          s_pa_settle = 0;
          s_pa_in_cone = false;
          s_pa_hold_dip = 0;
        }
      }
      if (s_pa_settle > 0) {
        s_pa_hold_dip++;
        if (s_pa_hold_dip_tot < 255) s_pa_hold_dip_tot++;
      }
    } else {
      s_pa_settle = 0;                         // hysteresis band or dip cap exhausted: reset hold
      s_pa_in_cone = false;
      s_pa_hold_dip = 0;
      s_pa_post_n = 0;
    }
  }

  // ---- Path B: relative rotation vs still-window-refreshed baseline + 3-stage confirmation (v0.1.32) ----
  // Disabled entirely in Conservative mode (Path A only; lying down stays dark).
  if (s_raise_sens == 0) {
    // conservative: Path B off
  } else {
    // v0.1.33 D3/A5: pose EMA ring + current clock (idle-move dynamics, settle-verify)
    s_rb_cur_ms = sample64;
    rb_pose_ring_push(pa_fx, pa_fy, pa_fz);
    // Clear post-fire hold latch once wrist leaves trigger pose (>=35 deg), exits VIEW_ZONE_B
    // (with hysteresis), or returns within <=10 deg of resting anchor (60 ms debounce).
    if (s_rb_post_fire_hold) {
      bool left_pose =
        (s_rb_has_last_trig && vec_cos_angle(s_rb_last_tx, s_rb_last_ty, s_rb_last_tz, x, y, z) < wrb_raise_cos()) ||
        (z > WRB_VIEW_EXIT_Z || y > WRB_VIEW_EXIT_Y) ||
        (s_rb_valid && vec_angle_x10_d((double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz,
                                       (double)pa_fx, (double)pa_fy, (double)pa_fz) <= 100);
      if (left_pose) {
        if (++s_rb_post_fire_away >= GAZE_POSE_DEBOUNCE) {
          s_rb_post_fire_hold = false;
          s_rb_post_fire_away = 0;
        }
      } else {
        s_rb_post_fire_away = 0;
      }
    }

  if (s_rb_stage == RB_STAGE_IDLE) {
    // v0.1.33 D3: dynamic idle-move replaces the static >= 6 deg S0 lock (17:29 stale-anchor
    // dead loop: a static pose offset from a stale anchor both blocked refill AND re-fired
    // Stage 1 forever). Refill requires true stillness (< 2.5 deg/400 ms); Stage 1 requires
    // real movement (wj > 150 mg OR >= 4.0 deg/400 ms).
    int idle_move = rb_idle_move_x10();
    bool idle_still = (wj <= WRB_STILL_JERK_MG) && (idle_move < (int)WRB_IDLE_STILL_X10);
    bool dyn_move = (wj > WRB_STILL_JERK_MG) || (idle_move >= (int)WRB_IDLE_MOVE_X10);
    if (idle_still) {
      // v0.1.32 P0b + v0.1.33 D2: dual-manifold refill (2-sample FIR reduces chest heartbeat/MEMS noise;
      // writes start-of-window wx/wy/wz on exact threshold tick to prevent baseline creep).
      bool in_vz = rb_in_view_manifold((double)pa_fx, (double)pa_fy, (double)pa_fz);
      bool near_last = s_rb_has_last_trig &&
                       (vec_angle_x10_d((double)s_rb_last_tx, (double)s_rb_last_ty, (double)s_rb_last_tz,
                                        (double)pa_fx, (double)pa_fy, (double)pa_fz) < WRB_M2_VIEW_GUARD_X10);
      if (!in_vz) {
        // Outside manifold (includes chest y>+260 and side/bed/hanging z>-550): 160 ms fast refill
        if (s_rb_still == 0) { s_rb_wx = (int16_t)pa_fx; s_rb_wy = (int16_t)pa_fy; s_rb_wz = (int16_t)pa_fz; }
        int wdrift = abs((int)pa_fx - (int)s_rb_wx) +
                     abs((int)pa_fy - (int)s_rb_wy) +
                     abs((int)pa_fz - (int)s_rb_wz);
        if (wdrift <= WRB_REFILL_DRIFT_MG) {
          if (++s_rb_still == WRB_REFILL_SAMPLES) {
            s_rb_bx = s_rb_wx; s_rb_by = s_rb_wy; s_rb_bz = s_rb_wz;
            s_rb_valid = true;
            rb_record_rest_anchor(s_rb_wx, s_rb_wy, s_rb_wz, sample64);
          }
        } else {
          s_rb_still = 0;
        }
      } else if (!s_b_viewing && !s_rb_post_fire_hold && !near_last &&
                 (s_last_light_ms == 0 || sample64 > s_last_light_ms + 3000ULL)) {
        // Rest inside manifold: slower 2.0 s refill, never near last viewing pose
        if (s_rb_still == 0) { s_rb_wx = (int16_t)pa_fx; s_rb_wy = (int16_t)pa_fy; s_rb_wz = (int16_t)pa_fz; }
        int wdrift = abs((int)pa_fx - (int)s_rb_wx) +
                     abs((int)pa_fy - (int)s_rb_wy) +
                     abs((int)pa_fz - (int)s_rb_wz);
        if (wdrift <= WRB_REFILL_DRIFT_MG) {
          if (++s_rb_still == WRB_REFILL_SLOW_SAMPLES) {
            s_rb_bx = s_rb_wx; s_rb_by = s_rb_wy; s_rb_bz = s_rb_wz;
            s_rb_valid = true;
            rb_record_rest_anchor(s_rb_wx, s_rb_wy, s_rb_wz, sample64);
          }
        } else {
          s_rb_still = 0;
        }
      } else {
        s_rb_still = 0;
      }
    } else if (dyn_move) {
      s_rb_still = 0;
      if (s_rb_valid && !s_rb_post_fire_hold) {
        // Stage 1: rotation starts -> FREEZE the baseline right here
        s_rb_stage = RB_STAGE_ROTATE;
        s_rb_start_ms = sample64;
        s_rb_ex = (double)x; s_rb_ey = (double)y; s_rb_ez = (double)z;
        int th0 = vec_angle_x10_d(s_rb_ex, s_rb_ey, s_rb_ez,
                                  (double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz);
        s_rb_max_deg_x10 = th0;
        s_rb_rate_n = 0;
        s_rb_peak_rate_x10 = 0;
        s_rb_was_extended = false;
        rb_update_rate(th0);
      }
    } else {
      // hysteresis band (2.5..4.0 deg/400 ms): neither refill nor Stage 1; anchor held
      s_rb_still = 0;
    }
  } else if (s_rb_stage == RB_STAGE_ROTATE) {
    s_rb_tot_n++;
    s_rb_ex = WRB_EMA_ALPHA * (double)x + (1.0 - WRB_EMA_ALPHA) * s_rb_ex;
    s_rb_ey = WRB_EMA_ALPHA * (double)y + (1.0 - WRB_EMA_ALPHA) * s_rb_ey;
    s_rb_ez = WRB_EMA_ALPHA * (double)z + (1.0 - WRB_EMA_ALPHA) * s_rb_ez;
    int th_x10 = vec_angle_x10_d(s_rb_ex, s_rb_ey, s_rb_ez,
                                 (double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz);
    if (th_x10 > s_rb_max_deg_x10) s_rb_max_deg_x10 = th_x10;
    rb_update_rate(th_x10);
    int raw_deg_x10 = vec_angle_x10_d((double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz,
                                      (double)x, (double)y, (double)z);
    if (s_rb_tot_n > rb_ctx_st1_n()) {
      int max_deg = (s_rb_max_deg_x10 + 5) / 10;
      if (max_deg >= 10) {
        rb_sync_diag_snap();
        diag_upload_enqueue(DIAG_UP_VETO, 1, DIAG_VETO_ST1_EXP,
                            (uint8_t)(max_deg > 180 ? 180 : max_deg), x, y, z);
        diag_raw_trigger_capture();
      }
      rb_reset_confirm();
      s_rb_still = 0;
      // v0.1.33 D3: static re-anchor if truly stationary (kills stale-anchor expiry loops)
      rb_static_reanchor_if_still(sample64);
    } else if (raw_deg_x10 >= rb_ctx_raise_deg_x10()) {
      // Stage 1 passed (contextual rotation reached) -> Stage 2: wait for EMA-smoothed angle plateau
      s_rb_stage = RB_STAGE_WAIT_END;
      s_rb_wait_n = 0;
      s_rb_plat_idx = 0;
      s_rb_plat_n = 0;
      // Seed EMA at entry sample to avoid stale lag from fast pre-arrival motion
      s_rb_ex = (double)x; s_rb_ey = (double)y; s_rb_ez = (double)z;
      int entry_x10 = vec_angle_x10_d(s_rb_ex, s_rb_ey, s_rb_ez,
                                      (double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz);
      if (entry_x10 > s_rb_max_deg_x10) s_rb_max_deg_x10 = entry_x10;
      rb_update_rate(entry_x10);
      s_rb_theta_x10[0] = (int16_t)entry_x10;
      s_rb_plat_idx = 1 % WRB_PLATEAU_SAMPLES;
      s_rb_plat_n = 1;
      s_rb_prog_max_x10 = entry_x10;
      s_rb_prog_n = 0;
      diag_raw_trigger_capture();
    }
  } else if (s_rb_stage == RB_STAGE_WAIT_END) {
    s_rb_tot_n++;
    s_rb_ex = WRB_EMA_ALPHA * (double)x + (1.0 - WRB_EMA_ALPHA) * s_rb_ex;
    s_rb_ey = WRB_EMA_ALPHA * (double)y + (1.0 - WRB_EMA_ALPHA) * s_rb_ey;
    s_rb_ez = WRB_EMA_ALPHA * (double)z + (1.0 - WRB_EMA_ALPHA) * s_rb_ez;
    int th_x10 = vec_angle_x10_d(s_rb_ex, s_rb_ey, s_rb_ez,
                                 (double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz);
    if (th_x10 > s_rb_max_deg_x10) s_rb_max_deg_x10 = th_x10;
    rb_update_rate(th_x10);
    int raw_deg_x10 = vec_angle_x10_d((double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz,
                                      (double)x, (double)y, (double)z);

    if (raw_deg_x10 < rb_ctx_raise_deg_x10()) {
      // Dropped back inside angle threshold: resume Stage 1 if within contextual window
      if (s_rb_tot_n > rb_ctx_st1_n()) {
        int max_deg = (s_rb_max_deg_x10 + 5) / 10;
        rb_sync_diag_snap();
        diag_upload_enqueue(DIAG_UP_VETO, 1, DIAG_VETO_ST1_EXP,
                            (uint8_t)(max_deg > 180 ? 180 : max_deg), x, y, z);
        rb_reset_confirm();
        s_rb_still = 0;
        // v0.1.33 D3: static re-anchor if truly stationary
        rb_static_reanchor_if_still(sample64);
      } else {
        s_rb_stage = RB_STAGE_ROTATE;
      }
    } else {
      s_rb_wait_n++;
      s_rb_theta_x10[s_rb_plat_idx] = (int16_t)th_x10;
      s_rb_plat_idx = (s_rb_plat_idx + 1) % WRB_PLATEAU_SAMPLES;
      if (s_rb_plat_n < WRB_PLATEAU_SAMPLES) s_rb_plat_n++;

      bool plateau_ok = false;
      int span_x10 = 999;
      if (s_rb_plat_n >= WRB_PLATEAU_SAMPLES) {
        int16_t tmin = s_rb_theta_x10[0], tmax = s_rb_theta_x10[0];
        for (int k = 1; k < WRB_PLATEAU_SAMPLES; k++) {
          if (s_rb_theta_x10[k] < tmin) tmin = s_rb_theta_x10[k];
          if (s_rb_theta_x10[k] > tmax) tmax = s_rb_theta_x10[k];
        }
        span_x10 = (int)tmax - (int)tmin;
        if (span_x10 < WRB_PLATEAU_MAX_X10) {
          plateau_ok = true;
        }
        // v0.1.33 D5: track minimum 200 ms span of this attempt
        if (s_rb_min_span_x10 == 0 || span_x10 < s_rb_min_span_x10) {
          s_rb_min_span_x10 = span_x10;
        }
      }

      if (plateau_ok) {
        // Stage 2 plateau established (< 4.0 deg across 200 ms, v0.1.33 D4) -> Stage 2.5: 0.20 s settling gap
        s_rb_stage = RB_STAGE_DELAY;
        s_rb_motion_end_ms = sample64;
        s_rb_px = s_rb_ex; s_rb_py = s_rb_ey; s_rb_pz = s_rb_ez;
        s_rb_delay_n = 0;
      } else {
        // v0.1.33 D4: extension = monotonic progress OR converging (span < 8.0 deg = braking to hover).
        // Never strangle a wrist that is braking mid-air just because rotation stopped growing.
        if (th_x10 >= s_rb_prog_max_x10 + WRB_PROG_STEP_X10) {
          s_rb_prog_max_x10 = th_x10;
          s_rb_prog_n = s_rb_wait_n;
        }
        int stall_n = s_rb_wait_n - s_rb_prog_n;
        bool chest = rb_is_chest_anchor();
        int ext_cap = chest ? WRB_WAIT_EXT_CHEST_N : WRB_WAIT_EXT_BED_N;
        int tot_cap = chest ? WRB_TOTAL_CAP_CHEST_N : WRB_TOTAL_CAP_BED_N;
        int rate_floor = (s_rb_max_deg_x10 >= 450) ? WRB_RATE_FLOOR_LARGE_X10 : WRB_RATE_FLOOR_SMALL_X10;
        bool allow_ext = (stall_n < WRB_PROG_STALL_N || span_x10 < 80) && (s_rb_tot_n <= tot_cap) &&
                         (s_rb_peak_rate_x10 >= rate_floor);
        if (s_rb_wait_n >= WRB_WAIT_TIMEOUT_N && allow_ext) {
          s_rb_was_extended = true;
        }
        if (s_rb_wait_n >= ext_cap || (s_rb_wait_n >= WRB_WAIT_TIMEOUT_N && !allow_ext)) {
          // Stage 2 timeout -> veto trigger; v0.1.32 P0a: keep s_rb_valid (do NOT disarm!)
          int max_deg = (s_rb_max_deg_x10 + 5) / 10;
          rb_sync_diag_snap();
          rb_reset_confirm();
          s_rb_still = 0;
          diag_record_veto(1, DIAG_VETO_TIMEOUT, x, y, z, max_deg);
          APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_LIGHT path_b_wait_timeout sens=%d deg=%d x=%d y=%d z=%d",
                  s_raise_sens, max_deg, (int)x, (int)y, (int)z);
        }
      }
    }
  } else if (s_rb_stage == RB_STAGE_DELAY) {
    // Stage 2.5 (v0.1.25 RTW): 0.20 s post-plateau gap so bed-landing rebound decays before Stage 3.
    s_rb_ex = WRB_EMA_ALPHA * (double)x + (1.0 - WRB_EMA_ALPHA) * s_rb_ex;
    s_rb_ey = WRB_EMA_ALPHA * (double)y + (1.0 - WRB_EMA_ALPHA) * s_rb_ey;
    s_rb_ez = WRB_EMA_ALPHA * (double)z + (1.0 - WRB_EMA_ALPHA) * s_rb_ez;
    int th_x10 = vec_angle_x10_d(s_rb_ex, s_rb_ey, s_rb_ez,
                                 (double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz);
    if (th_x10 > s_rb_max_deg_x10) s_rb_max_deg_x10 = th_x10;

    int drift_x10 = vec_angle_x10_d(s_rb_ex, s_rb_ey, s_rb_ez, s_rb_px, s_rb_py, s_rb_pz);
    if (drift_x10 > WRB_DELAY_DRIFT_X10) {
      rb_cancel_and_reanchor(sample64, drift_x10, "delay", x, y, z);
    } else if (++s_rb_delay_n >= WRB_DELAY_SAMPLES) {
      // 0.20 s settling gap complete -> open 0.40 s RTW Stage 3 confirmation window
      s_rb_stage = RB_STAGE_CONFIRM;
      s_rb_conf_n = 0;
      s_rb_conf_sumsq = 0;
    }
  } else if (s_rb_stage == RB_STAGE_CONFIRM) {
    // Stage 3 (v0.1.25 RTW + v0.1.32 P0a/P1/P2'/P5/M2): 0.40 s window.
    s_rb_ex = WRB_EMA_ALPHA * (double)x + (1.0 - WRB_EMA_ALPHA) * s_rb_ex;
    s_rb_ey = WRB_EMA_ALPHA * (double)y + (1.0 - WRB_EMA_ALPHA) * s_rb_ey;
    s_rb_ez = WRB_EMA_ALPHA * (double)z + (1.0 - WRB_EMA_ALPHA) * s_rb_ez;
    int th_x10 = vec_angle_x10_d(s_rb_ex, s_rb_ey, s_rb_ez,
                                 (double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz);
    if (th_x10 > s_rb_max_deg_x10) s_rb_max_deg_x10 = th_x10;
    int drift_x10 = vec_angle_x10_d(s_rb_ex, s_rb_ey, s_rb_ez, s_rb_px, s_rb_py, s_rb_pz);

    if (drift_x10 > WRB_DELAY_DRIFT_X10) {
      rb_cancel_and_reanchor(sample64, drift_x10, "confirm", x, y, z);
    } else if (th_x10 < rb_ctx_raise_deg_x10()) {
      // Smoothed angle dipped below contextual raise threshold mid-confirm: cancel & upload telemetry
      rb_sync_diag_snap();
      diag_upload_enqueue(DIAG_UP_VETO, 1, DIAG_VETO_CANCEL_TH, (uint8_t)(th_x10 / 10), x, y, z);
      rb_reset_confirm();
      s_rb_still = 0;
      APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_LIGHT path_b_confirm_cancel sens=%d th10=%d",
              s_raise_sens, th_x10);
    } else if (s_accel_has_prev2) {
      s_rb_conf_d2[s_rb_conf_n] = d2;
      if (s_rb_conf_n >= WRB_CONFIRM_SKIP) {
        s_rb_conf_sumsq += (int64_t)d2 * d2;
      }
      s_rb_conf_n++;

      // Dead-still sub-slice veto: any 160 ms (8-sample) slice with RMS < 10 mg -> veto!
      bool dead_veto = false;
      int64_t slice_sumsq = 0;
      if (s_rb_conf_n >= WRB_DEAD_SLICE_SAMPLES) {
        for (int k = s_rb_conf_n - WRB_DEAD_SLICE_SAMPLES; k < s_rb_conf_n; k++) {
          int32_t v = s_rb_conf_d2[k];
          slice_sumsq += (int64_t)v * v;
        }
        int64_t dead_thresh = (int64_t)WRB_DEAD_SLICE_SAMPLES *
                              WRB_DEAD_RMS_MG * WRB_DEAD_RMS_MG;
        if (slice_sumsq < dead_thresh) {
          dead_veto = true;
        }
      }

      if (dead_veto) {
        // Hand settled dead-still on bed/chest: veto trigger; v0.1.32 P0a keeps s_rb_valid.
        // v0.1.33 A5: immediate rest-anchor refresh requires 800 ms settle verification
        // (closes the single-motion 16-24 ms false-anchor blind spot of v0.1.32)
        int n_seen = s_rb_conf_n;
        int max_deg = (s_rb_max_deg_x10 + 5) / 10;
        double end_ex = s_rb_ex, end_ey = s_rb_ey, end_ez = s_rb_ez;
        bool still_outside = rb_pose_settle_ok() &&
                             !rb_in_view_manifold(end_ex, end_ey, end_ez);
        rb_sync_diag_snap();
        rb_reset_confirm();
        s_rb_still = 0;
        diag_record_veto(1, DIAG_VETO_DEAD, x, y, z, max_deg);
        if (still_outside) {
          s_rb_bx = (int32_t)round_i(end_ex);
          s_rb_by = (int32_t)round_i(end_ey);
          s_rb_bz = (int32_t)round_i(end_ez);
          s_rb_valid = true;
          rb_record_rest_anchor((int16_t)s_rb_bx, (int16_t)s_rb_by, (int16_t)s_rb_bz, sample64);
        }
        APP_LOG(APP_LOG_LEVEL_INFO,
                "SOLUNAR_LIGHT path_b_dead_veto sens=%d deg=%d n=%d slice_sumsq=%d",
                s_raise_sens, max_deg, n_seen, (int)slice_sumsq);
      } else if (s_rb_conf_n >= WRB_CONFIRM_SAMPLES) {
        // Full 0.40 s window passed without dead-still slice: check tremor, speed, P2', P5
        const int rms_n = WRB_CONFIRM_SAMPLES - WRB_CONFIRM_SKIP;
        int64_t thresh = (int64_t)rms_n *
                         WRB_TREMOR_RMS_MG * WRB_TREMOR_RMS_MG;
        bool held = s_rb_conf_sumsq >= thresh;
        int64_t sumsq_val = s_rb_conf_sumsq;
        int max_deg = (s_rb_max_deg_x10 + 5) / 10;
        int max_x10 = s_rb_max_deg_x10;
        int end_th_x10 = th_x10;
        int peak_rate = s_rb_peak_rate_x10;
        bool was_ext = s_rb_was_extended;
        bool chest_anch = rb_is_chest_anchor();
        bool hang_anch = rb_is_hanging_anchor();
        double end_ex = s_rb_ex, end_ey = s_rb_ey, end_ez = s_rb_ez;
        uint64_t delay_ms = (sample64 >= s_rb_motion_end_ms) ? (sample64 - s_rb_motion_end_ms) : 0;
        int32_t nx = x, ny = y, nz = z;
        // v0.1.33 D2: dual manifold evaluation at end pose
        int end_ang_v = vec_angle_x10_d(end_ex, end_ey, end_ez,
                                        (double)WRA_STD_X, (double)WRA_STD_Y, (double)WRA_STD_Z);
        bool m1_pose = (end_ez <= (double)WRB_CHEST_Z_MAX) && (end_ey <= (double)WRB_VIEW_Y_MAX);
        bool m2_pose = (end_ey <= (double)WRB_M2_Y_MAX) &&
                       (end_ez >= (double)WRB_CHEST_Z_MAX) && (end_ez <= (double)WRB_M2_Z_MAX) &&
                       (fabs(end_ex) <= (double)WRB_M2_X_ABS);
        bool side_sleep = (end_ex <= (double)WRB_SIDE_X_MIN) && (end_ez > (double)WRB_CHEST_Z_MAX);
        bool in_manifold_pose = m1_pose || m2_pose;   // pose-only region (refill / refresh / near_last)
        int ceil_x10 = hang_anch ? WRB_POSE_CEIL_HANG_X10 : WRB_POSE_CEIL_LYING_X10;
        bool m1_ok = m1_pose && !side_sleep && (end_ang_v <= ceil_x10);
        bool in_m2 = m2_pose && (max_x10 >= WRB_M2_MIN_ROT_X10);  // M2 fire needs >= 35 deg rotation
        bool pose_ok = (m1_ok || in_m2) && !side_sleep;
        int rate_floor = (max_x10 >= 450 || m2_pose) ? WRB_RATE_FLOOR_LARGE_X10 : WRB_RATE_FLOOR_SMALL_X10;
        int near_rest_d = rb_nearest_rest_dist_x10(end_ex, end_ey, end_ez, false);
        rb_sync_diag_snap();
        rb_reset_confirm();
        s_rb_still = 0;
        if (!held) {
          // Mild tremor below 25 mg RMS: veto; P0a keeps s_rb_valid; A5 settle-verify before refresh!
          diag_record_veto(1, DIAG_VETO_LOW_RMS, (int16_t)nx, (int16_t)ny, (int16_t)nz, max_deg);
          if (rb_pose_settle_ok() && !in_manifold_pose) {
            s_rb_bx = (int32_t)round_i(end_ex);
            s_rb_by = (int32_t)round_i(end_ey);
            s_rb_bz = (int32_t)round_i(end_ez);
            s_rb_valid = true;
            rb_record_rest_anchor((int16_t)s_rb_bx, (int16_t)s_rb_by, (int16_t)s_rb_bz, sample64);
          }
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT path_b_still_adopt sens=%d deg=%d sumsq=%d",
                  s_raise_sens, max_deg, (int)sumsq_val);
        } else if (peak_rate < rate_floor ||
                   (was_ext && !chest_anch && max_deg < (WRB_EXT_MIN_DEG_X10 / 10))) {
          // v0.1.33 A4 dual floor: large rotation >=45 deg (incl M2) 10 deg/s, else 14 deg/s
          diag_record_veto(1, DIAG_VETO_SLOW, (int16_t)nx, (int16_t)ny, (int16_t)nz, max_deg);
          // v0.1.33 D3: static re-anchor if truly stationary (breaks stale-anchor loops)
          rb_static_reanchor_if_still(sample64);
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT path_b_slow_veto sens=%d deg=%d rate=%d floor=%d ext=%d",
                  s_raise_sens, max_deg, peak_rate, rate_floor, was_ext ? 1 : 0);
        } else if ((max_x10 - end_th_x10) > WRB_DROOP_GAP_X10) {
          // v0.1.33 A3: peak-vs-end droop veto (e.g. 17:28:56 droop then hover)
          diag_record_veto(1, DIAG_VETO_DROOP, (int16_t)nx, (int16_t)ny, (int16_t)nz, max_deg);
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT path_b_droop_veto sens=%d max10=%d end10=%d",
                  s_raise_sens, max_x10, end_th_x10);
        } else if (!pose_ok) {
          // v0.1.33 D2: dual-manifold end-pose veto
          // A5: refresh rest anchor only after 800 ms settle verification
          diag_record_veto(1, DIAG_VETO_POSE, (int16_t)nx, (int16_t)ny, (int16_t)nz, max_deg);
          if (!in_manifold_pose && rb_pose_settle_ok()) {
            s_rb_bx = (int32_t)round_i(end_ex);
            s_rb_by = (int32_t)round_i(end_ey);
            s_rb_bz = (int32_t)round_i(end_ez);
            s_rb_valid = true;
            rb_record_rest_anchor((int16_t)s_rb_bx, (int16_t)s_rb_by, (int16_t)s_rb_bz, sample64);
          }
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT path_b_pose_veto sens=%d deg=%d angV10=%d y=%d z=%d",
                  s_raise_sens, max_deg, end_ang_v, (int)round_i(end_ey), (int)round_i(end_ez));
        } else if (near_rest_d <= (int)WRB_REST_VETO_X10 &&
                   (max_x10 - end_th_x10) >= (int)WRB_REST_RETURN_GAP_X10) {
          // v0.1.33 D1/A2: return-to-rest veto (<= 20 deg of rest anchor ring OR main baseline)
          // exempts real raises via return-leg signature (apex-end gap < 10 deg for completed raises)
          diag_record_veto(1, DIAG_VETO_REST, (int16_t)nx, (int16_t)ny, (int16_t)nz, max_deg);
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT path_b_rest_veto sens=%d deg=%d near=%d gap10=%d",
                  s_raise_sens, max_deg, near_rest_d, max_x10 - end_th_x10);
        } else if (try_fire_smart_light(1, sample64, x, y, z, (int)sumsq_val)) {
          s_b_viewing = true;
          s_b_vx = nx; s_b_vy = ny; s_b_vz = nz;
          s_b_away_cnt = 0;
          s_last_view_ms = sample64;
          sync_detail_auto_exit("path_b_view");
          lit_path = 2;
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT path_b_confirm_delay ms=%lu deg=%d rate=%d angV10=%d",
                  (unsigned long)delay_ms, max_deg, peak_rate, end_ang_v);
        }
      }
    }
  }

  // ---- Path R (v0.1.35): faithful lucaboox/pebble-raise-to-wake rev 15 @ 25 Hz (2:1 decimation) ----
  // Active in Normal (1) & Aggressive (2) only; Conservative (0) never enters this branch.
  s_rtw_decim ^= 1;
  if (s_rtw_decim == 0 && lit_path == 0) {
    s_rtw_clock_ms += RTW_SAMPLE_INTERVAL_MS;
    if (s_light_owned && s_rtw_clock_ms > s_light_owned_ms &&
        (s_rtw_clock_ms - s_light_owned_ms) > (uint64_t)RTW_INTERACTION_RELEASE_MS) {
      s_light_owned = false;
      rtw_detector_release_view(&s_rtw);
    }
    bool ext_in_retain = false;
    if (s_rtw.state == RTW_VIEWING) {
      if (s_light_owned_path == 0) {
        ext_in_retain = (pa_cos > wra_exit_cos());
      } else if (s_light_owned_path == 1) {
        ext_in_retain = s_b_viewing;
      }
    }
    RtwState prev_st = s_rtw.state;
    RtwEvent rtw_ev = rtw_detector_update_ex(&s_rtw, x, y, z, s_rtw_clock_ms, false, ext_in_retain);
    if (prev_st == RTW_ARMED && s_rtw.state == RTW_ROTATING) {
      s_rtw_attempt_vetoed = false;
    }
    if (rtw_ev == RTW_EVENT_RAISE) {
      s_pr_diag_snap.valid = 1;
      s_pr_diag_snap.box = s_rtw.last_box;
      s_pr_diag_snap.rot_mg = rtw_detector_rot_mg(&s_rtw);
      s_pr_diag_snap.box_dist = rtw_detector_view_dist_mg(&s_rtw);
      s_pr_diag_snap.v2r_ms = (uint16_t)(s_rtw.view_to_raise_ms > 65535U ? 65535U : s_rtw.view_to_raise_ms);
      s_pr_diag_snap.rx = (int16_t)s_rtw.resting.x;
      s_pr_diag_snap.ry = (int16_t)s_rtw.resting.y;
      s_pr_diag_snap.rz = (int16_t)s_rtw.resting.z;
      if (try_fire_smart_light(2, sample64, x, y, z, (int)s_pr_diag_snap.rot_mg)) {
        lit_path = 3;
        s_last_view_ms = sample64;
        sync_detail_auto_exit("path_r_view");
      } else {
        s_pr_diag_snap.valid = 0;
        rtw_detector_release_view(&s_rtw);
      }
    } else if (rtw_ev == RTW_EVENT_LOWERED) {
      sync_detail_auto_exit("path_r_away");
      if (s_rtw.lowered_fully) {
        uint64_t age_ms = (s_light_owned && s_rtw_clock_ms >= s_light_owned_ms)
                            ? (s_rtw_clock_ms - s_light_owned_ms) : 99999ULL;
        const char *blk = NULL;
        if (!s_lower_off) {
          blk = "cfg_off";
        } else if (window_stack_get_top_window() != s_win) {
          blk = "not_main_win";
        } else if (!s_light_owned || age_ms > (uint64_t)RTW_INTERACTION_RELEASE_MS) {
          blk = "not_owned_or_expired";
        } else if (s_has_interact && s_rtw_clock_ms >= s_last_interact_ms &&
                   (s_rtw_clock_ms - s_last_interact_ms) < LOWER_OFF_INTERACT_GUARD_MS) {
          blk = "recent_interact";
        }
        if (blk == NULL) {
          uint8_t own_p = s_light_owned_path;
          s_light_owned = false;
          light_enable(false);
          s_pr_diag_snap.valid = 1;
          s_pr_diag_snap.box = s_rtw.last_box;
          s_pr_diag_snap.rot_mg = rtw_detector_rot_mg(&s_rtw);
          s_pr_diag_snap.box_dist = rtw_detector_view_dist_mg(&s_rtw);
          s_pr_diag_snap.v2r_ms = (uint16_t)(age_ms > 65535ULL ? 65535U : age_ms);
          s_pr_diag_snap.rx = (int16_t)s_rtw.resting.x;
          s_pr_diag_snap.ry = (int16_t)s_rtw.resting.y;
          s_pr_diag_snap.rz = (int16_t)s_rtw.resting.z;
          diag_upload_enqueue(DIAG_UP_LOWER_OFF, own_p, 0, 0, x, y, z);
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT lower_off path=%c age_ms=%lu x=%d y=%d z=%d",
                  diag_path_char(own_p), (unsigned long)age_ms, (int)x, (int)y, (int)z);
        } else if (s_light_owned) {
          APP_LOG(APP_LOG_LEVEL_INFO,
                  "SOLUNAR_LIGHT lower_off_blocked reason=%s path=%c age_ms=%lu",
                  blk, diag_path_char(s_light_owned_path), (unsigned long)age_ms);
          s_light_owned = false;
        }
      } else {
        s_light_owned = false;
      }
    } else {
      uint8_t v_code = DIAG_VETO_NONE;
      if (s_rtw.block_reason == RTW_BLOCK_TIMEOUT) {
        v_code = DIAG_VETO_RTW_TIMEOUT;
      } else if (s_rtw.block_reason == RTW_BLOCK_RESTING_HAND) {
        v_code = DIAG_VETO_RTW_RESTING;
      } else if (s_rtw.block_reason == RTW_BLOCK_GRAVITY &&
                 (prev_st == RTW_ROTATING || prev_st == RTW_CONFIRMING_VIEW) &&
                 s_rtw.state == RTW_WAIT_LOWERED) {
        v_code = DIAG_VETO_RTW_GRAVITY;
      } else if (prev_st == RTW_CONFIRMING_VIEW && s_rtw.state == RTW_ROTATING &&
                 s_rtw_clock_ms >= s_rtw_last_veto_ms + 1000ULL) {
        if (s_rtw.block_reason == RTW_BLOCK_VIEW) v_code = DIAG_VETO_RTW_VIEW;
        else if (s_rtw.block_reason == RTW_BLOCK_MOTION) v_code = DIAG_VETO_RTW_MOTION;
        else if (s_rtw.block_reason == RTW_BLOCK_DIRECTION) v_code = DIAG_VETO_RTW_DIR;
        else if (s_rtw.block_reason == RTW_BLOCK_ROTATION) v_code = DIAG_VETO_RTW_ROT;
      } else if (!s_rtw_attempt_vetoed && s_rtw.state == RTW_ROTATING &&
                 rtw_detector_box_id(&s_rtw) != RTW_BOX_NONE &&
                 (s_rtw.block_reason == RTW_BLOCK_ROTATION || s_rtw.block_reason == RTW_BLOCK_DIRECTION)) {
        v_code = (s_rtw.block_reason == RTW_BLOCK_ROTATION) ? DIAG_VETO_RTW_ROT : DIAG_VETO_RTW_DIR;
        s_rtw_attempt_vetoed = true;
      }
      if (v_code != DIAG_VETO_NONE) {
        uint8_t box_id = rtw_detector_box_id(&s_rtw);
        uint16_t rot_mg = rtw_detector_rot_mg(&s_rtw);
        uint16_t dist_mg = rtw_detector_view_dist_mg(&s_rtw);
        int rot_deg = vec_angle_x10_d((double)s_rtw.resting.x, (double)s_rtw.resting.y, (double)s_rtw.resting.z,
                                      (double)s_rtw.gravity.x, (double)s_rtw.gravity.y, (double)s_rtw.gravity.z) / 10;
        s_pr_diag_snap.valid = 1;
        s_pr_diag_snap.box = box_id;
        s_pr_diag_snap.rot_mg = rot_mg;
        s_pr_diag_snap.box_dist = dist_mg;
        s_pr_diag_snap.v2r_ms = 0;
        s_pr_diag_snap.rx = (int16_t)s_rtw.resting.x;
        s_pr_diag_snap.ry = (int16_t)s_rtw.resting.y;
        s_pr_diag_snap.rz = (int16_t)s_rtw.resting.z;
        s_rtw_last_veto_ms = s_rtw_clock_ms;
        diag_record_veto(2, v_code, x, y, z, rot_deg);
        APP_LOG(APP_LOG_LEVEL_INFO,
                "SOLUNAR_LIGHT path_r_veto reason=%s sens=%d box=%s rot_mg=%u dist_mg=%u deg=%d x=%d y=%d z=%d",
                diag_veto_reason_str(v_code), s_raise_sens, rtw_box_name(box_id),
                (unsigned)rot_mg, (unsigned)dist_mg, rot_deg, (int)x, (int)y, (int)z);
      }
    }
  }
  }

  return lit_path;
}

static void arm_bezel_candidate(uint64_t ts_ms, bool from_hw_tap, int16_t ox, int16_t oy, int16_t oz) {
  if (s_bezel_cand.active || toggle_in_cooldown(ts_ms)) return;
  int32_t g300x = 0, g300y = 0, g300z = 0;
  int32_t g180x = 0, g180y = 0, g180z = 0;
  int32_t pax = 0, pay = 0, paz = 0;
  int32_t bx = 0, by = 0, bz = 0;
  if (!bezel_hist_avg(14, 16, &g300x, &g300y, &g300z)) return;
  if (!bezel_hist_avg(8, 10, &g180x, &g180y, &g180z)) return;
  if (!bezel_hist_avg(6, 8, &pax, &pay, &paz)) return;
  if (!bezel_hist_avg(1, 2, &bx, &by, &bz)) return;

  memset(&s_bezel_cand, 0, sizeof(s_bezel_cand));
  s_bezel_cand.active = true;
  s_bezel_cand.from_hw_tap = from_hw_tap;
  s_bezel_cand.onset_ms = ts_ms;
  s_bezel_cand.guard_pre300_x = g300x;
  s_bezel_cand.guard_pre300_y = g300y;
  s_bezel_cand.guard_pre300_z = g300z;
  s_bezel_cand.guard_pre180_x = g180x;
  s_bezel_cand.guard_pre180_y = g180y;
  s_bezel_cand.guard_pre180_z = g180z;
  s_bezel_cand.pre_ax = pax;
  s_bezel_cand.pre_ay = pay;
  s_bezel_cand.pre_az = paz;
  s_bezel_cand.base_x = bx;
  s_bezel_cand.base_y = by;
  s_bezel_cand.base_z = bz;
  s_bezel_cand.active_width = from_hw_tap ? 0 : 1;
  s_bezel_cand.impulse_sum = from_hw_tap ? 0
                             : (abs((int)ox - (int)bx) + abs((int)oy - (int)by) + abs((int)oz - (int)bz));
  // Pre-onset quietness across -200..-40 ms (offsets 2..10 in s_bh_*) rejects typing burst end-stops
  int pre_j = 0;
  for (int off = 2; off < 10 && off < s_bh_count; off++) {
    int i1 = (s_bh_head - off + BEZEL_HIST_LEN) % BEZEL_HIST_LEN;
    int i2 = (s_bh_head - (off + 1) + BEZEL_HIST_LEN) % BEZEL_HIST_LEN;
    int j = abs((int)s_bh_x[i1] - (int)s_bh_x[i2]) +
            abs((int)s_bh_y[i1] - (int)s_bh_y[i2]) +
            abs((int)s_bh_z[i1] - (int)s_bh_z[i2]);
    if (j > pre_j) pre_j = j;
  }
  s_bezel_cand.pre_max_jerk = pre_j;

  // v0.1.29: 1.0 s pre-onset cumulative smoothed rotation across up to 10 x 100 ms chunks
  int avail = (s_bh_count < BEZEL_LONG_WIN_SAMPLES) ? s_bh_count : BEZEL_LONG_WIN_SAMPLES;
  int n_chunks = avail / BEZEL_LONG_CHUNK_N;
  int cum_x10 = 0;
  if (n_chunks >= 2) {
    double prev_cx = 0.0, prev_cy = 0.0, prev_cz = 0.0;
    for (int c = 0; c < n_chunks; c++) {
      int o_start = c * BEZEL_LONG_CHUNK_N + 1;
      int32_t sx = 0, sy = 0, sz = 0;
      for (int k = 0; k < BEZEL_LONG_CHUNK_N; k++) {
        int idx = (s_bh_head - (o_start + k) + BEZEL_HIST_LEN) % BEZEL_HIST_LEN;
        sx += s_bh_x[idx];
        sy += s_bh_y[idx];
        sz += s_bh_z[idx];
      }
      double cx = (double)sx / (double)BEZEL_LONG_CHUNK_N;
      double cy = (double)sy / (double)BEZEL_LONG_CHUNK_N;
      double cz = (double)sz / (double)BEZEL_LONG_CHUNK_N;
      if (c > 0) {
        cum_x10 += vec_angle_x10_d(prev_cx, prev_cy, prev_cz, cx, cy, cz);
      }
      prev_cx = cx; prev_cy = cy; prev_cz = cz;
    }
  }
  int long_deg = (cum_x10 + 5) / 10;
  if (long_deg > 255) long_deg = 255;
  s_bezel_cand.long_rot_deg = long_deg;
}

static bool step_bezel_candidate(int16_t x, int16_t y, int16_t z, int jerk, uint64_t sample_ms) {
  if (!s_bezel_cand.active) return false;

  s_bezel_cand.samples_seen++;

  // Phase 1 (+20..+100 ms): waveform discrimination (v0.1.27 calibrated)
  if (!s_bezel_cand.short_passed) {
    int dev = abs((int)x - (int)s_bezel_cand.base_x) +
              abs((int)y - (int)s_bezel_cand.base_y) +
              abs((int)z - (int)s_bezel_cand.base_z);
    if (s_bezel_cand.samples_seen == 1) {
      s_bezel_cand.impulse_sum += dev;
    }
    if (dev >= BEZEL_WIDTH_DEV_THRESH) {
      s_bezel_cand.active_width++;
    }

    // Tail window: +60..+100 ms for post-event gravity; +80..+100 ms for settled jerk
    if (s_bezel_cand.samples_seen >= 3) {
      s_bezel_cand.post_sx += x;
      s_bezel_cand.post_sy += y;
      s_bezel_cand.post_sz += z;
      s_bezel_cand.post_cnt++;
    }
    if (s_bezel_cand.samples_seen >= 4 && jerk > s_bezel_cand.tail_max_jerk) {
      s_bezel_cand.tail_max_jerk = jerk;
    }

    if (s_bezel_cand.samples_seen < BEZEL_EVAL_SAMPLES) return false;

    int32_t post_x = s_bezel_cand.post_sx / s_bezel_cand.post_cnt;
    int32_t post_y = s_bezel_cand.post_sy / s_bezel_cand.post_cnt;
    int32_t post_z = s_bezel_cand.post_sz / s_bezel_cand.post_cnt;
    s_bezel_cand.post100_x = post_x;
    s_bezel_cand.post100_y = post_y;
    s_bezel_cand.post100_z = post_z;

    double c_full = vec_cos_angle(s_bezel_cand.pre_ax, s_bezel_cand.pre_ay, s_bezel_cand.pre_az,
                                  post_x, post_y, post_z);
    double c_post = vec_cos_angle(s_bezel_cand.base_x, s_bezel_cand.base_y, s_bezel_cand.base_z,
                                  post_x, post_y, post_z);
    double c_pre  = vec_cos_angle(s_bezel_cand.pre_ax, s_bezel_cand.pre_ay, s_bezel_cand.pre_az,
                                  s_bezel_cand.base_x, s_bezel_cand.base_y, s_bezel_cand.base_z);
    double min_cos = c_full;
    if (c_post < min_cos) min_cos = c_post;
    if (c_pre  < min_cos) min_cos = c_pre;

    bool imp_ok   = s_bezel_cand.from_hw_tap || (s_bezel_cand.impulse_sum >= BEZEL_MIN_IMPULSE_MG);
    bool pre_ok   = (s_bezel_cand.pre_max_jerk <= BEZEL_TAIL_MAX_JERK);
    bool width_ok = (s_bezel_cand.active_width <= BEZEL_MAX_WIDTH_SAMPLES);
    bool decay_ok = (s_bezel_cand.tail_max_jerk <= BEZEL_TAIL_MAX_JERK);
    bool angle_ok = (min_cos >= BEZEL_MIN_COS_ANGLE);

    if (!(imp_ok && pre_ok && width_ok && decay_ok && angle_ok)) {
      int width_v = s_bezel_cand.active_width;
      int tail_v  = s_bezel_cand.tail_max_jerk;
      int imp_v   = (int)s_bezel_cand.impulse_sum;
      int pre_v   = s_bezel_cand.pre_max_jerk;
      s_bezel_cand.active = false;
      APP_LOG(APP_LOG_LEVEL_INFO,
              "SOLUNAR_GESTURE bezel_reject imp=%d pre=%d w=%d tail=%d cos1000=%d",
              imp_v, pre_v, width_v, tail_v, (int)(min_cos * 1000.0));
      diag_upload_enqueue(DIAG_UP_TAP_REJECT, 0, DIAG_TAP_REJ_WAVEFORM, 0, 0, 0, 0);
      return false;
    }

    // Wrist-raise pre-guardrail (-300 ms .. +100 ms): reject fast wrist raises
    // whose terminal snap-stop shock mimicked a brief tap pulse.
    double gp1 = vec_cos_angle(s_bezel_cand.guard_pre300_x, s_bezel_cand.guard_pre300_y,
                               s_bezel_cand.guard_pre300_z,
                               s_bezel_cand.base_x, s_bezel_cand.base_y, s_bezel_cand.base_z);
    double gp2 = vec_cos_angle(s_bezel_cand.guard_pre300_x, s_bezel_cand.guard_pre300_y,
                               s_bezel_cand.guard_pre300_z,
                               post_x, post_y, post_z);
    double gp3 = vec_cos_angle(s_bezel_cand.guard_pre180_x, s_bezel_cand.guard_pre180_y,
                               s_bezel_cand.guard_pre180_z,
                               post_x, post_y, post_z);
    double g_pre_min = gp1;
    if (gp2 < g_pre_min) g_pre_min = gp2;
    if (gp3 < g_pre_min) g_pre_min = gp3;

    if (g_pre_min < BEZEL_GUARD_MIN_COS) {
      int gdeg = (int)(acos(g_pre_min < -1.0 ? -1.0 : (g_pre_min > 1.0 ? 1.0 : g_pre_min)) * (180.0 / M_PI) + 0.5);
      if (gdeg > 255) gdeg = 255;
      s_bezel_cand.active = false;
      APP_LOG(APP_LOG_LEVEL_INFO,
              "SOLUNAR_GESTURE bezel_reject_guard phase=pre gcos1000=%d deg=%d",
              (int)(g_pre_min * 1000.0), gdeg);
      diag_upload_enqueue(DIAG_UP_TAP_REJECT, 0, DIAG_TAP_REJ_GUARDRAIL, (uint8_t)gdeg, 0, 0, 0);
      return false;
    }

    // v0.1.29: 1.0 s pre-onset cumulative smoothed rotation guardrail (catches 10:36:42 slow turn & walking)
    if (s_bezel_cand.long_rot_deg > BEZEL_LONG_MAX_DEG) {
      int ldeg = s_bezel_cand.long_rot_deg;
      s_bezel_cand.active = false;
      APP_LOG(APP_LOG_LEVEL_INFO,
              "SOLUNAR_GESTURE bezel_reject_guard phase=pre1s deg=%d", ldeg);
      diag_upload_enqueue(DIAG_UP_TAP_REJECT, 0, DIAG_TAP_REJ_GUARDRAIL_LONG, (uint8_t)ldeg, 0, 0, 0);
      return false;
    }

    // Short waveform + pre-300ms guardrail passed: observe through +300 ms to catch
    // launch-jerk wrist raises and repeated typing chatter.
    s_bezel_cand.short_passed = true;
    return false;
  }

  // Phase 2 (+120..+300 ms): quiet post-tap tail (+120..+240 ms) + post-300 ms guardrail
  if (s_bezel_cand.samples_seen <= BEZEL_QUIET_END_SAMPLE && jerk > s_bezel_cand.tail_max_jerk) {
    s_bezel_cand.tail_max_jerk = jerk;
  }
  if (s_bezel_cand.samples_seen >= 13) {
    s_bezel_cand.gpost_sx += x;
    s_bezel_cand.gpost_sy += y;
    s_bezel_cand.gpost_sz += z;
    s_bezel_cand.gpost_cnt++;
  }
  if (s_bezel_cand.samples_seen < BEZEL_GUARD_POST_SAMPLES) return false;

  int32_t gpost_x = s_bezel_cand.gpost_sx / s_bezel_cand.gpost_cnt;
  int32_t gpost_y = s_bezel_cand.gpost_sy / s_bezel_cand.gpost_cnt;
  int32_t gpost_z = s_bezel_cand.gpost_sz / s_bezel_cand.gpost_cnt;

  double go1 = vec_cos_angle(s_bezel_cand.guard_pre300_x, s_bezel_cand.guard_pre300_y,
                             s_bezel_cand.guard_pre300_z, gpost_x, gpost_y, gpost_z);
  double go2 = vec_cos_angle(s_bezel_cand.base_x, s_bezel_cand.base_y, s_bezel_cand.base_z,
                             gpost_x, gpost_y, gpost_z);
  double go3 = vec_cos_angle(s_bezel_cand.post100_x, s_bezel_cand.post100_y, s_bezel_cand.post100_z,
                             gpost_x, gpost_y, gpost_z);
  double g_post_min = go1;
  if (go2 < g_post_min) g_post_min = go2;
  if (go3 < g_post_min) g_post_min = go3;

  bool from_hw = s_bezel_cand.from_hw_tap;
  uint64_t onset_ms = s_bezel_cand.onset_ms;
  int tail_v = s_bezel_cand.tail_max_jerk;
  s_bezel_cand.active = false;

  if (tail_v > BEZEL_TAIL_MAX_JERK) {
    APP_LOG(APP_LOG_LEVEL_INFO,
            "SOLUNAR_GESTURE bezel_reject_tail tail=%d", tail_v);
    diag_upload_enqueue(DIAG_UP_TAP_REJECT, 0, DIAG_TAP_REJ_WAVEFORM, 0, 0, 0, 0);
    return false;
  }

  if (g_post_min < BEZEL_GUARD_MIN_COS) {
    int gdeg = (int)(acos(g_post_min < -1.0 ? -1.0 : (g_post_min > 1.0 ? 1.0 : g_post_min)) * (180.0 / M_PI) + 0.5);
    if (gdeg > 255) gdeg = 255;
    APP_LOG(APP_LOG_LEVEL_INFO,
            "SOLUNAR_GESTURE bezel_reject_guard phase=post gcos1000=%d deg=%d",
            (int)(g_post_min * 1000.0), gdeg);
    diag_upload_enqueue(DIAG_UP_TAP_REJECT, 0, DIAG_TAP_REJ_GUARDRAIL, (uint8_t)gdeg, 0, 0, 0);
    return false;
  }

  // v0.1.29 hybrid: tight post-tap settling check (+100..+300 ms drift <= 8 deg, zero extra latency)
  int post_drift_deg = (vec_angle_x10_d((double)s_bezel_cand.post100_x,
                                        (double)s_bezel_cand.post100_y,
                                        (double)s_bezel_cand.post100_z,
                                        (double)gpost_x, (double)gpost_y, (double)gpost_z) + 5) / 10;
  if (post_drift_deg > BEZEL_POST_SETTLE_MAX_DEG) {
    if (post_drift_deg > 255) post_drift_deg = 255;
    APP_LOG(APP_LOG_LEVEL_INFO,
            "SOLUNAR_GESTURE bezel_reject_guard phase=post_settle deg=%d", post_drift_deg);
    diag_upload_enqueue(DIAG_UP_TAP_REJECT, 0, DIAG_TAP_REJ_GUARDRAIL_POST, (uint8_t)post_drift_deg, 0, 0, 0);
    return false;
  }

  register_bezel_tap(sample_ms, onset_ms, from_hw ? "bezel_hw" : "bezel_wave");
  return true;
}

static void accel_data_handler(AccelData *data, uint32_t num_samples) {
  if (!data || num_samples == 0) return;

  uint64_t batch_end_ms = now_epoch_ms();

  for (uint32_t i = 0; i < num_samples; i++) {
    if (data[i].did_vibrate) {
      // Ignore watch vibration so incoming notifications never false-trigger
      s_accel_has_prev = false;
      s_accel_has_prev2 = false;
      s_gaze_view_cnt = 0;
      s_gaze_away_cnt = 0;
      s_b_away_cnt = 0;
      bezel_reset_state();
      smart_raise_reset();
      if (s_raise_sens > 0) {
        rtw_detector_on_vibrate(&s_rtw, s_rtw_clock_ms);
      }
      continue;
    }

    int16_t x = data[i].x;
    int16_t y = data[i].y;
    int16_t z = data[i].z;

    uint64_t offset_ms = (uint64_t)(num_samples - 1 - i) * 20ULL;
    uint64_t sample_ms = (data[i].timestamp > 0)
                           ? data[i].timestamp
                           : ((batch_end_ms > offset_ms) ? (batch_end_ms - offset_ms) : batch_end_ms);
    s_last_sample_ms = sample_ms;

    // Track viewing pose with hysteresis & 60 ms debounce for gaze-driven animation
    if (z <= WRIST_VIEW_Z_MAX) {
      s_gaze_away_cnt = 0;
      if (!s_gaze_viewing && ++s_gaze_view_cnt >= GAZE_POSE_DEBOUNCE) {
        s_gaze_viewing = true;
        on_gaze_enter();
      }
    } else if (z >= WRIST_AWAY_Z_MIN) {
      s_gaze_view_cnt = 0;
      if (s_gaze_viewing && ++s_gaze_away_cnt >= GAZE_POSE_DEBOUNCE) {
        s_gaze_viewing = false;
        on_gaze_leave();
      }
    } else {
      s_gaze_view_cnt = 0;
      s_gaze_away_cnt = 0;
    }

    // Track exit from Path B lying-down viewing pose (60 ms debounce; v0.1.32 hysteresis prevents HIST#2 deadlock)
    if (s_b_viewing) {
      bool b_left = (vec_cos_angle(s_b_vx, s_b_vy, s_b_vz, x, y, z) < wrb_raise_cos()) ||
                    (z > WRB_VIEW_EXIT_Z || y > WRB_VIEW_EXIT_Y) ||
                    (s_rb_valid && vec_angle_x10_d((double)s_rb_bx, (double)s_rb_by, (double)s_rb_bz,
                                                   (double)x, (double)y, (double)z) <= 100);
      if (b_left) {
        if (++s_b_away_cnt >= GAZE_POSE_DEBOUNCE) {
          s_b_viewing = false;
          s_b_away_cnt = 0;
          sync_detail_auto_exit("path_b_away");
        }
      } else {
        s_b_away_cnt = 0;
      }
    }
    if (is_viewing_pose()) {
      s_last_view_ms = sample_ms;
    }

    if (s_accel_has_prev) {
      int dx = abs((int)x - (int)s_prev_x);
      int dy = abs((int)y - (int)s_prev_y);
      int dz = abs((int)z - (int)s_prev_z);
      int jerk = dx + dy + dz;
      int jerk2 = s_accel_has_prev2
                    ? (abs((int)x - (int)s_prev2_x) +
                       abs((int)y - (int)s_prev2_y) +
                       abs((int)z - (int)s_prev2_z))
                    : 0;

      // Always-on 50 Hz bezel knock detector with waveform + +/-300 ms wrist-raise guardrail
      if (s_bezel_cand.active) {
        step_bezel_candidate(x, y, z, jerk, sample_ms);
      } else {
        int max_d1 = dx;
        if (dy > max_d1) max_d1 = dy;
        if (dz > max_d1) max_d1 = dz;

        bool hit = (jerk >= BEZEL_JERK1_THRESH) || (max_d1 >= BEZEL_AXIS_THRESH) ||
                   (s_accel_has_prev2 && jerk2 >= BEZEL_JERK2_THRESH && jerk >= BEZEL_JERK2_MIN1);
        if (hit) {
          arm_bezel_candidate(sample_ms, false, x, y, z);
        }
      }

      // Dual-path Smart Raise Light (Suunto Core Like v0.9.28, never opens detail page);
      // also counts as looking when lying down so animation wakes via 10 s window.
      int lit_path = step_smart_raise_light(x, y, z, jerk, sample_ms);
      if (lit_path > 0) {
        if (s_anim_mode == ANIM_MODE_LOOKING && window_stack_get_top_window() == s_win) {
          trigger_interact_window("smart_raise");
        }
      }
    }

    bezel_hist_push(x, y, z);

    if (s_accel_has_prev) {
      s_prev2_x = s_prev_x;
      s_prev2_y = s_prev_y;
      s_prev2_z = s_prev_z;
      s_accel_has_prev2 = true;
    }
    s_prev_x = x;
    s_prev_y = y;
    s_prev_z = z;
    s_accel_has_prev = true;
  }
}

// Supplementary hardware tap interrupt: catches ultra-brief (<20ms) knocks
// via the accelerometer ASIC DSP on any axis (X/Y/Z), gated through the same
// waveform/angle verifier so wrist raises cannot false-trigger.
static void tap_supplement_cb(AccelAxisType axis, int32_t dir) {
  (void)axis; (void)dir;
  arm_bezel_candidate(s_last_sample_ms > 0 ? s_last_sample_ms : now_epoch_ms(), true, 0, 0, 0);
}

static void apply_accel_subscription(void) {
  bool want_accel = !s_in_deep_sleep;
  if (!want_accel) {
    if (s_accel_subscribed) {
      accel_tap_service_unsubscribe();
      accel_data_service_unsubscribe();
      s_accel_subscribed = false;
    }
    s_gaze_viewing = false;
    s_gaze_view_cnt = 0;
    s_gaze_away_cnt = 0;
    s_b_viewing = false;
    s_b_away_cnt = 0;
    sync_detail_auto_exit("deep_sleep");
    freeze_animation("deep_sleep");
    return;
  }
  if (!s_accel_subscribed) {
    bezel_reset_state();
    smart_raise_reset();
    s_accel_has_prev = false;
    s_accel_has_prev2 = false;
    s_gaze_view_cnt = 0;
    s_gaze_away_cnt = 0;
    s_b_away_cnt = 0;
    accel_service_set_sampling_rate(ACCEL_SAMPLING_50HZ);
    accel_data_service_subscribe(BEZEL_ACCEL_BATCH_SIZE, accel_data_handler);
    accel_tap_service_subscribe(tap_supplement_cb);
    s_accel_subscribed = true;
    sync_detail_auto_exit("accel_resume");
  }
}

#if defined(PBL_HEALTH)
static void update_sleep_pause(void) {
  HealthActivityMask act = health_service_peek_current_activities();
  // diagnostics: sleep-session light counter (any Health sleep activity)
  bool in_sleep = (act & (HealthActivitySleep | HealthActivityRestfulSleep)) != 0;
  if (in_sleep && !s_diag_in_sleep) {
    s_diag.sleep_cur = 0;
    diag_save();
  } else if (!in_sleep && s_diag_in_sleep) {
    s_diag.sleep_last = s_diag.sleep_cur;
    diag_save();
  }
  s_diag_in_sleep = in_sleep;
  bool deep = s_sleep_pause && ((act & HealthActivityRestfulSleep) != 0);
  if (deep != s_in_deep_sleep) {
    s_in_deep_sleep = deep;
    if (deep) {
      s_diag.pause_start = (uint32_t)time(NULL);
    } else {
      s_diag.pause_end = (uint32_t)time(NULL);
    }
    diag_save();
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_SLEEP pause=%d act=%u",
            s_in_deep_sleep ? 1 : 0, (unsigned)act);
    apply_accel_subscription();
  }
}

static void health_handler(HealthEventType event, void *context) {
  (void)context;
  if (event == HealthEventSleepUpdate || event == HealthEventSignificantUpdate) {
    update_sleep_pause();
  }
}
#endif

/* ------------------------------------------------------------ messaging */

static int parse_tuple_int(const Tuple *t, int fallback) {
  if (!t) return fallback;
  if (t->type == TUPLE_CSTRING && t->length > 0) {
    const char *s = t->value->cstring;
    if (s[0] == '\0') return fallback;
    if (strcmp(s, "true") == 0) return 1;
    if (strcmp(s, "false") == 0) return 0;
    return atoi(s);
  }
  if (t->type == TUPLE_INT || t->type == TUPLE_UINT) {
    return (int)t->value->int32;
  }
  return fallback;
}

static void inbox(DictionaryIterator *it, void *ctx) {
  (void)ctx;
  bool got_data = false;
  bool anim_changed = false;
  Tuple *t;
  if ((t = dict_find(it, MESSAGE_KEY_Invert))) {
    s_invert = parse_tuple_int(t, 0) != 0;
    persist_write_int(PERSIST_INVERT, s_invert ? 1 : 0);
  }
  if ((t = dict_find(it, MESSAGE_KEY_PressureShow))) {
    s_show_press = parse_tuple_int(t, 1) != 0;
    persist_write_int(PERSIST_PRESS, s_show_press ? 1 : 0);
  }
  if ((t = dict_find(it, MESSAGE_KEY_AnimMode))) {
    s_anim_mode = normalize_anim_mode(parse_tuple_int(t, ANIM_MODE_LOOKING));
    persist_write_int(PERSIST_ANIM_MODE, s_anim_mode);
    anim_changed = true;
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_CFG set anim_mode=%d", s_anim_mode);
  }
  if ((t = dict_find(it, MESSAGE_KEY_AnimDuration))) {
    s_anim_duration_sec = normalize_anim_duration(parse_tuple_int(t, ANIM_DURATION_DEFAULT));
    persist_write_int(PERSIST_ANIM_DURATION, s_anim_duration_sec);
    anim_changed = true;
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_CFG set anim_dur=%d", s_anim_duration_sec);
  }
  if ((t = dict_find(it, MESSAGE_KEY_DataRefresh))) {
    s_data_refresh = normalize_data_refresh(parse_tuple_int(t, 30));
    persist_write_int(PERSIST_DATA_REFRESH, s_data_refresh);
  }
  if ((t = dict_find(it, MESSAGE_KEY_SmartRaiseLight))) {
    s_smart_light = parse_tuple_int(t, 1) != 0;
    persist_write_int(PERSIST_SMART_LIGHT, s_smart_light ? 1 : 0);
    smart_raise_reset();
    if (!s_smart_light) {
      s_b_viewing = false;
      s_b_away_cnt = 0;
      sync_detail_auto_exit("cfg_smart_light");
    }
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_CFG set smart_light=%d", s_smart_light ? 1 : 0);
  }
  if ((t = dict_find(it, MESSAGE_KEY_RaiseSensitivity))) {
    s_raise_sens = normalize_raise_sens(parse_tuple_int(t, 0));
    persist_write_int(PERSIST_RAISE_SENS, s_raise_sens);
    smart_raise_reset();
    if (s_raise_sens == 0) {
      s_b_viewing = false;
      s_b_away_cnt = 0;
      sync_detail_auto_exit("cfg_raise_sens");
    }
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_CFG set raise_sens=%d", s_raise_sens);
  }
  if ((t = dict_find(it, MESSAGE_KEY_SleepPause))) {
    s_sleep_pause = parse_tuple_int(t, 1) != 0;
    persist_write_int(PERSIST_SLEEP_PAUSE, s_sleep_pause ? 1 : 0);
#if defined(PBL_HEALTH)
    update_sleep_pause();
#endif
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_CFG set sleep_pause=%d", s_sleep_pause ? 1 : 0);
  }
  if ((t = dict_find(it, MESSAGE_KEY_LowerOff))) {
    s_lower_off = parse_tuple_int(t, 1) != 0;
    persist_write_int(PERSIST_LOWER_OFF, s_lower_off ? 1 : 0);
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_CFG set lower_off=%d", s_lower_off ? 1 : 0);
  }
  if ((t = dict_find(it, MESSAGE_KEY_DiagUpload))) {
    bool next_on = parse_tuple_int(t, 0) != 0;
    if (next_on && !s_diag_upload) {
      // Opening test mode resets counters and starts a new session (epoch sec)
      diag_clear();
      uint32_t sess = (uint32_t)time(NULL);
      if (sess == 0) sess = 1;
      s_diag_session = sess;
      s_diag_upload = true;
      diag_up_cancel_timer();
      s_up_head = 0;
      s_up_count = 0;
      s_up_inflight = 0;
      s_up_retries = 0;
      diag_raw_reset();
      persist_write_int(PERSIST_DIAG_UPLOAD, 1);
      persist_write_int(PERSIST_DIAG_SESSION, (int32_t)s_diag_session);
      APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG upload_mode on=1 session=%lu",
              (unsigned long)s_diag_session);
    } else if (!next_on && s_diag_upload) {
      s_diag_upload = false;
      diag_up_cancel_timer();
      s_up_head = 0;
      s_up_count = 0;
      s_up_inflight = 0;
      s_up_retries = 0;
      diag_raw_reset();
      persist_write_int(PERSIST_DIAG_UPLOAD, 0);
      APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DIAG upload_mode on=0");
    }
  }
  if ((t = dict_find(it, MESSAGE_KEY_DiagClear)) && parse_tuple_int(t, 0) != 0) {
    diag_clear();
    send_diag();
  }
  if (dict_find(it, MESSAGE_KEY_DiagRequest)) {
    send_diag();
  }
  if ((t = dict_find(it, MESSAGE_KEY_Lang))) {
    if (t->type == TUPLE_CSTRING && t->length > 0) {
      s_lang = parse_lang_code(t->value->cstring);
    } else {
      s_lang = normalize_lang_id(parse_tuple_int(t, LANG_EN));
    }
    persist_write_int(PERSIST_LANG, (int)s_lang);
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_CFG set lang=%s(%d)",
            WATCH_I18N[s_lang].code, (int)s_lang);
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
  if ((t = dict_find(it, MESSAGE_KEY_WeatherValid))) {
    s_data.weather_valid = t->value->int32;
    s_weather_live = (s_data.weather_valid != 0);
    got_data = true;
  }
#undef GETI
  if (got_data) {
    persist_write_data(PERSIST_DATA, &s_data, sizeof(s_data));
    APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_DATA rx playing=%d ticks=%d wx=%d",
            s_anim_playing ? 1 : 0, s_phase_ticks, (int)s_data.weather);
  }
  if (anim_changed) {
    apply_anim_mode_policy();
  }
  // When frozen, layer_mark_dirty repaints exactly one static frame without waking animation.
  if (s_scene) layer_mark_dirty(s_scene);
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

static void main_win_appear(Window *win) {
  (void)win;
  bool from_auto_exit = s_auto_exiting_detail;
  s_auto_exiting_detail = false;
  if (!from_auto_exit && s_anim_mode == ANIM_MODE_LOOKING) {
    trigger_interact_window("appear");
  }
}

static void main_win_disappear(Window *win) {
  (void)win;
  freeze_animation("disappear");
}

static void detail_win_load(Window *win) {
  Layer *root = window_get_root_layer(win);
  GRect b = layer_get_bounds(root);
  s_detail_layer = layer_create(b);
  layer_set_update_proc(s_detail_layer, detail_update);
  layer_add_child(root, s_detail_layer);
}

static void detail_win_appear(Window *win) {
  (void)win;
  sync_detail_auto_exit("detail_appear");
}

static void detail_win_disappear(Window *win) {
  (void)win;
  cancel_detail_exit_timer();
  if (!s_auto_exiting_detail) {
    mark_user_interaction(0);
  }
}

static void detail_win_unload(Window *win) {
  (void)win;
  if (s_detail_layer) {
    layer_destroy(s_detail_layer);
    s_detail_layer = NULL;
  }
}

static void init(void) {
  memset(&s_data, 0, sizeof(s_data));
  if (persist_exists(PERSIST_DATA)) persist_read_data(PERSIST_DATA, &s_data, sizeof(s_data));
  if (persist_exists(PERSIST_INVERT)) s_invert = persist_read_int(PERSIST_INVERT) != 0;
  if (persist_exists(PERSIST_PRESS)) s_show_press = persist_read_int(PERSIST_PRESS) != 0;
  if (persist_exists(PERSIST_ANIM_MODE)) {
    s_anim_mode = normalize_anim_mode(persist_read_int(PERSIST_ANIM_MODE));
  } else if (persist_exists(PERSIST_ANIM_RATE)) {
    // One-time migration from legacy AnimRate: Off (0) -> Off, any other rate -> While looking
    int old_rate = persist_read_int(PERSIST_ANIM_RATE);
    s_anim_mode = (old_rate == 0) ? ANIM_MODE_OFF : ANIM_MODE_LOOKING;
    persist_write_int(PERSIST_ANIM_MODE, s_anim_mode);
  } else {
    s_anim_mode = ANIM_MODE_LOOKING;
  }
  if (persist_exists(PERSIST_ANIM_DURATION)) {
    s_anim_duration_sec = normalize_anim_duration(persist_read_int(PERSIST_ANIM_DURATION));
  }
  if (persist_exists(PERSIST_DATA_REFRESH)) {
    s_data_refresh = normalize_data_refresh(persist_read_int(PERSIST_DATA_REFRESH));
  }
  if (persist_exists(PERSIST_SMART_LIGHT)) {
    s_smart_light = persist_read_int(PERSIST_SMART_LIGHT) != 0;
  }
  if (persist_exists(PERSIST_RAISE_SENS)) {
    s_raise_sens = normalize_raise_sens(persist_read_int(PERSIST_RAISE_SENS));
  }
  if (persist_exists(PERSIST_SLEEP_PAUSE)) {
    s_sleep_pause = persist_read_int(PERSIST_SLEEP_PAUSE) != 0;
  }
  if (persist_exists(PERSIST_LOWER_OFF)) {
    s_lower_off = persist_read_int(PERSIST_LOWER_OFF) != 0;
  }
  diag_load();
  if (persist_exists(PERSIST_DIAG_UPLOAD)) {
    s_diag_upload = persist_read_int(PERSIST_DIAG_UPLOAD) != 0;
  }
  if (persist_exists(PERSIST_DIAG_SESSION)) {
    s_diag_session = (uint32_t)persist_read_int(PERSIST_DIAG_SESSION);
  }
  if (s_diag_upload && s_diag_session == 0) {
    s_diag_session = (uint32_t)time(NULL);
    if (s_diag_session == 0) s_diag_session = 1;
  }
  if (persist_exists(PERSIST_LANG)) {
    s_lang = normalize_lang_id(persist_read_int(PERSIST_LANG));
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "SOLUNAR_CFG init smart_light=%d raise_sens=%d sleep_pause=%d lower_off=%d anim_mode=%d anim_dur=%d lang=%s",
          s_smart_light ? 1 : 0, s_raise_sens, s_sleep_pause ? 1 : 0, s_lower_off ? 1 : 0, s_anim_mode, s_anim_duration_sec, WATCH_I18N[s_lang].code);

  s_win = window_create();
  window_set_window_handlers(s_win, (WindowHandlers){
    .load = main_win_load,
    .appear = main_win_appear,
    .disappear = main_win_disappear,
    .unload = NULL,
  });

  s_detail_win = window_create();
  window_set_window_handlers(s_detail_win, (WindowHandlers){
    .load = detail_win_load,
    .appear = detail_win_appear,
    .disappear = detail_win_disappear,
    .unload = detail_win_unload,
  });

  window_stack_push(s_win, true);

  app_message_register_inbox_received(inbox);
  app_message_register_inbox_dropped(in_drop);
  app_message_register_outbox_sent(out_sent);
  app_message_register_outbox_failed(out_failed);
  app_message_open(512, 384);

  tick_timer_service_subscribe(MINUTE_UNIT, minute_tick_cb);

  // Health deep-sleep monitor (initial peek BEFORE first accel subscription so
  // launching/returning during deep sleep starts paused).
#if defined(PBL_HEALTH)
  if (health_service_events_subscribe(health_handler, NULL)) {
    s_health_subscribed = true;
  }
  update_sleep_pause();
#endif
  // Always-on 50 Hz bezel-tap detector + gaze-driven animation & Smart Raise Light feed
  apply_accel_subscription();
  app_focus_service_subscribe_handlers((AppFocusHandlers){
    .did_focus = on_app_focus,
  });
}

static void deinit(void) {
  stop_anim_timers();
  cancel_detail_exit_timer();
  diag_up_cancel_timer();
  app_focus_service_unsubscribe();
  if (s_accel_subscribed) {
    accel_tap_service_unsubscribe();
    accel_data_service_unsubscribe();
    s_accel_subscribed = false;
  }
#if defined(PBL_HEALTH)
  if (s_health_subscribed) {
    health_service_events_unsubscribe();
    s_health_subscribed = false;
  }
#endif
  tick_timer_service_unsubscribe();
  if (s_scene) { layer_destroy(s_scene); s_scene = NULL; }
  if (s_detail_layer) { layer_destroy(s_detail_layer); s_detail_layer = NULL; }
  window_destroy(s_win);
  window_destroy(s_detail_win);
  if (s_font_cjk) { fonts_unload_custom_font(s_font_cjk); s_font_cjk = NULL; }
  if (s_font_lat) { fonts_unload_custom_font(s_font_lat); s_font_lat = NULL; }
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
