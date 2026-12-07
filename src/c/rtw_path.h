/*
 * Path R — Raise-to-Wake detector core ported from lucaboox/pebble-raise-to-wake
 * (rev 15, commit d0f1ccf). Mechanism port (not full package distribution).
 *
 * Original MIT License notice preserved verbatim:
 *
 * MIT License
 *
 * Copyright (c) 2026 lucaboox
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

// Verbatim RTW rev 15 tuning constants (25 Hz / 40 ms tick, milli-g).
#define RTW_DETECTOR_REVISION 15
#define RTW_SAMPLE_INTERVAL_MS 40

// Sensitivity mapping: Solunar Normal -> RTW Normal (420 mg, 3); Aggressive -> RTW High (330 mg, 3).
#define RTW_SENSITIVITY_HIGH 0   // ~19 degrees, 3 samples
#define RTW_SENSITIVITY_NORMAL 1 // ~24 degrees, 3 samples
#define RTW_SENSITIVITY_LOW 2    // ~30 degrees, 4 samples
#define RTW_SENSITIVITY_ROTATION_MG(level) \
  ((level) == RTW_SENSITIVITY_HIGH ? 330 : (level) == RTW_SENSITIVITY_LOW ? 520 : 420)
#define RTW_SENSITIVITY_CONFIRM_SAMPLES(level) ((level) == RTW_SENSITIVITY_LOW ? 4 : 3)

#define RTW_DEFAULT_CONFIRM_SAMPLES 3
#define RTW_MIN_CONFIRM_SAMPLES 2
#define RTW_MAX_CONFIRM_SAMPLES 10

// Upright viewing box (Standard default: y <= -530, ~32 deg toward viewer).
#define RTW_VIEW_X_MIN_MG (-550)
#define RTW_VIEW_X_MAX_MG 550
#define RTW_VIEW_Y_MIN_MG (-1150)
#define RTW_VIEW_Y_MAX_MG (-530)
#define RTW_VIEW_ANGLE_STANDARD 0
#define RTW_VIEW_ANGLE_LOWER 1
#define RTW_VIEW_ANGLE_FLAT 2
#define RTW_VIEW_ANGLE_LEVEL 3
#define RTW_VIEW_ANGLE_Y_MAX_MG(level) \
  ((level) == RTW_VIEW_ANGLE_LOWER ? -380 : (level) == RTW_VIEW_ANGLE_FLAT ? -230 : \
   (level) == RTW_VIEW_ANGLE_LEVEL ? -80 : RTW_VIEW_Y_MAX_MG)
#define RTW_VIEW_Z_MIN_MG (-1100)
#define RTW_VIEW_Z_MAX_MG 450

// Wider outer boundary: leave this region before confirming lowering.
#define RTW_RETAIN_X_MIN_MG (-650)
#define RTW_RETAIN_X_MAX_MG 650
#define RTW_RETAIN_Y_MIN_MG (-1250)
#define RTW_RETAIN_Y_MAX_MG (-350)
#define RTW_RETAIN_Y_MARGIN_MG (RTW_RETAIN_Y_MAX_MG - RTW_VIEW_Y_MAX_MG)
#define RTW_RETAIN_Z_MIN_MG (-1200)
#define RTW_RETAIN_Z_MAX_MG 550

// Nighttime lying-on-back viewing box (20:00..08:00 local time, screen facing down).
#define RTW_LYING_VIEW_X_MIN_MG (-550)
#define RTW_LYING_VIEW_X_MAX_MG 550
#define RTW_LYING_VIEW_Y_MIN_MG (-1000)
#define RTW_LYING_VIEW_Y_MAX_MG 600
#define RTW_LYING_VIEW_Z_MIN_MG 600
#define RTW_LYING_VIEW_Z_MAX_MG 1100
#define RTW_LYING_RETAIN_X_MIN_MG (-650)
#define RTW_LYING_RETAIN_X_MAX_MG 650
#define RTW_LYING_RETAIN_Y_MIN_MG (-1150)
#define RTW_LYING_RETAIN_Y_MAX_MG 750
#define RTW_LYING_RETAIN_Z_MIN_MG 450
#define RTW_LYING_RETAIN_Z_MAX_MG 1200
#define RTW_LYING_ROTATION_MG 600
#define RTW_LYING_EXTRA_CONFIRM_SAMPLES 8
#define RTW_LYING_MIN_TREMOR_MG 25
#define RTW_LYING_TREMOR_SKIP_SAMPLES 2
#define RTW_LYING_NIGHT_START_HOUR 20
#define RTW_LYING_NIGHT_END_HOUR 8

#define RTW_GRAVITY_FILTER_DIVISOR 2
#define RTW_GRAVITY_MIN_MG 700
#define RTW_GRAVITY_MAX_MG 1300
#define RTW_TRANSIENT_GRAVITY_MIN_MG 250
#define RTW_TRANSIENT_GRAVITY_MAX_MG 2500
#define RTW_TRANSIENT_MOTION_MAX_MS 400
#define RTW_ROTATION_START_MG 220
#define RTW_ROTATION_TOTAL_MG 420
#define RTW_MIN_ROTATION_TOTAL_MG 250
#define RTW_MAX_ROTATION_TOTAL_MG 900
#define RTW_VIEW_PROGRESS_MG_SQUARED 10000
#define RTW_STABLE_DELTA_MG 140
#define RTW_STABLE_RESIDUAL_MG 180
#define RTW_LOWER_CONFIRM_SAMPLES 3
#define RTW_REST_REFRESH_SAMPLES 8
#define RTW_REST_REFRESH_DRIFT_MG 40
#define RTW_REARM_VIEW_MARGIN_MG 75
#define RTW_ROTATION_TIMEOUT_MS 2000
#define RTW_COOLDOWN_MS 500
#define RTW_MAX_SAMPLE_GAP_MS 250
#define RTW_VIBRATION_HOLDOFF_MS 200
#define RTW_INTERACTION_RELEASE_MS 10000

typedef enum {
  RTW_WAIT_LOWERED,
  RTW_ARMED,
  RTW_ROTATING,
  RTW_CONFIRMING_VIEW,
  RTW_VIEWING
} RtwState;

typedef enum {
  RTW_EVENT_NONE,
  RTW_EVENT_RAISE,
  RTW_EVENT_LOWERED
} RtwEvent;

typedef enum {
  RTW_BLOCK_NONE,
  RTW_BLOCK_LOWERED,
  RTW_BLOCK_COOLDOWN,
  RTW_BLOCK_ROTATION,
  RTW_BLOCK_DIRECTION,
  RTW_BLOCK_VIEW,
  RTW_BLOCK_MOTION,
  RTW_BLOCK_CONFIRMATION,
  RTW_BLOCK_GAP,
  RTW_BLOCK_TIMESTAMP,
  RTW_BLOCK_VIBRATION,
  RTW_BLOCK_GRAVITY,
  RTW_BLOCK_TIMEOUT,
  RTW_BLOCK_FILTER,
  RTW_BLOCK_REST_REFRESH,
  RTW_BLOCK_RESTING_HAND
} RtwBlockReason;

typedef enum {
  RTW_BOX_NONE = 0,
  RTW_BOX_UPRIGHT = 1,
  RTW_BOX_LYING = 2
} RtwBoxId;

typedef struct {
  int32_t x, y, z;
} RtwVector;

typedef struct {
  RtwState state;
  RtwBlockReason block_reason;
  RtwVector gravity, resting, previous, previous2, rest_anchor;
  uint64_t last_sample_ms, rotation_start_ms, last_raise_ms, last_vibration_ms;
  uint64_t view_entry_ms;
  uint64_t transient_start_ms;
  uint32_t view_to_raise_ms;
  int64_t tremor_sum;
  int32_t rotation_total_mg;
  int32_t view_y_max_mg;
  uint8_t view_samples, lower_samples, required_view_samples, rest_samples;
  uint8_t last_box; // RtwBoxId at trigger or last step
  bool filter_ready, have_timestamp, cooldown, vibration_holdoff, have_view_entry;
  bool transient_motion;
  bool view_released;
  bool lying_view;
  bool lowered_fully;
} RtwDetector;

void rtw_detector_init(RtwDetector *d, unsigned confirmation_samples,
                       unsigned rotation_total_mg);
void rtw_detector_resume(RtwDetector *d);
void rtw_detector_release_view(RtwDetector *d);
void rtw_detector_set_lying_view(RtwDetector *d, bool enabled);
void rtw_detector_set_view_angle(RtwDetector *d, unsigned level);
bool rtw_detector_in_view(const RtwDetector *d);

// Unified VIEWING latch when another Solunar path (A or B) fires the light.
void rtw_detector_enter_viewing(RtwDetector *d, uint64_t now);
// Apply vibration invalidation + 200 ms holdoff.
void rtw_detector_on_vibrate(RtwDetector *d, uint64_t now);

// Verbatim RTW update (ext_in_retain = false).
RtwEvent rtw_detector_update(RtwDetector *d, int16_t x, int16_t y, int16_t z,
                             uint64_t timestamp_ms, bool did_vibrate);
// Extended update: when ext_in_retain is true during RTW_VIEWING (used when Path A/B
// owns the light and the wrist is still inside A/B's viewing region), do not exit VIEWING.
RtwEvent rtw_detector_update_ex(RtwDetector *d, int16_t x, int16_t y, int16_t z,
                                uint64_t timestamp_ms, bool did_vibrate,
                                bool ext_in_retain);

// Telemetry helpers (no Pebble API dependencies).
uint8_t rtw_detector_box_id(const RtwDetector *d);
uint16_t rtw_detector_rot_mg(const RtwDetector *d);
uint16_t rtw_detector_view_dist_mg(const RtwDetector *d);
const char *rtw_state_name(RtwState state);
const char *rtw_block_reason_name(RtwBlockReason reason);
const char *rtw_box_name(uint8_t box_id);
