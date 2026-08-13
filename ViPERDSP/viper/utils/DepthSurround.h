#pragma once

#include "BiquadF.h"
#include "TimeConstDelay.h"

// DepthSurround v9 — FieldSurround architecture upgrade (audit-driven).
//
// Changes vs v8 (audit findings F1-F8):
//   F1  REAR now uses the TRUE side signal S = (L-R)/2 (ambience), not the
//       v8 per-channel mix (0.85L+0.15R = M+0.7S which leaked mid/direct
//       into the rear field). Trade-off: wet mirror on extreme 100% hard-
//       pan returns to ~4 dB (side flips with input polarity, crossfeed
//       does not) — measured & documented; pan <=75% stays <2 dB.
//   F3  MidImage now controls the M component ONLY via M/S reconstruction:
//       dry = M*mid + S  (previously dry*(0.75+0.25*mid) scaled S too).
//   F4  Crossfeed gain = 0.596 (-4.5 dB, Bauer/Bs2b reference) instead of
//       0.45 (-6.9 dB).
//   F5  Parameter smoothing: one-pole ramp (~10 ms) on all wet gains
//       (anti-zipper on Depth/Widening changes during playback).
//   F8  Denormal flush in all-pass and delay state (ARM without FTZ).
//
// Architecture (unchanged core, research as v8):
//   FRONT   dry (M*mid + S, re-encoded) + frontal cues (notch 7k/peak 4k)
//           + Bauer crossfeed (LP 700 Hz, ~300 us, -4.5 dB)
//   REAR    S -> HP crossover (bass mono) -> all-pass (0.45/0.65)
//           -> delay L 12 ms / R 10 ms -> LP 8k + notch 9.5k + shelf -3 dB
//   REFL    6 taps L 11-51 / R 13-53 ms, per-tap LPF darkening
//   DIFFUSE 2-stage all-pass per ear, different coefficients (low IC)
//   SUM     dry + smoothed wet stages -> soft ceiling 0.98
//
// Slider mapping (app API unchanged; app MidImage raw fixed to 0..100):
//   Depth    -> strength 0..7500 -> depth_w = 1-(1-d)^4
//   Widening -> rear + crossfeed amount
//   MidImage -> M component gain (0..1; 1 = full mid)
//   Crossover-> bass-mono HP frequency on the rear path

class DepthSurround {
public:
    DepthSurround();

    void Process(float *samples, uint32_t size);

    void SetStrength(uint32_t value);
    void SetWiden(float value);
    void SetMidImage(float value);
    void SetCrossover(float hz);
    void SetSamplingRate(uint32_t sampling_rate);

    void RefreshStrength(uint32_t strength);

private:
    bool enable_;

    uint32_t strength_;
    uint32_t sampling_rate_of_ = 44100;
    float depth_w_;
    float widen_;
    float mid_image_;
    float crossover_hz_;

    // Target gains (RefreshStrength) + smoothed (Process)
    float cross_gain_;
    float rear_gain_;
    float refl_gain_;
    float diffuse_gain_;
    float sm_cross_ = 0.0f;
    float sm_rear_ = 0.0f;
    float sm_refl_ = 0.0f;
    float sm_diffuse_ = 0.0f;
    float alpha_ = 0.0f;   // one-pole smoothing coefficient (~10 ms)

    // ---- FRONT ----
    TimeConstDelay cross_delay_[2];
    BiquadF cross_lp_[2];
    BiquadF front_notch_[2];
    BiquadF front_peak_[2];

    // ---- REAR ----
    BiquadF rear_hp_[2];
    BiquadF rear_lp_[2];
    BiquadF rear_notch_[2];
    BiquadF rear_shelf_[2];
    TimeConstDelay rear_delay_[2];
    float ap_x1_[2] = {};
    float ap_y1_[2] = {};
    float ap_c_[2] = {};

    // ---- REFLECTIONS ----
    TimeConstDelay refl_delay_[6][2];
    BiquadF refl_lp_[6][2];
    float refl_tap_gain_[6] = {};

    // ---- DIFFUSE (2-stage all-pass per ear) ----
    float dap_x1_[2][2] = {};
    float dap_y1_[2][2] = {};
    float dap_c_[2][2] = {};

    // Feedforward all-pass with denormal flush:
    // y = -c*x[n] + x[n-1] + c*y[n-1]
    inline float Allpass(float x, float &x1, float &y1, float c) {
        const float y = -c * x + x1 + c * y1;
        x1 = x;
        y1 = (y > -1e-30f && y < 1e-30f) ? 0.0f : y;
        return y1;
    }

    inline float Diffuse(float x, int ch) {
        float v = Allpass(x, dap_x1_[ch][0], dap_y1_[ch][0], dap_c_[ch][0]);
        return Allpass(v, dap_x1_[ch][1], dap_y1_[ch][1], dap_c_[ch][1]);
    }

    inline float SoftCeil(float x) {
        const float limit = 0.98f;
        if (x > limit) return limit + (x - limit) * 0.25f;
        if (x < -limit) return -limit + (x + limit) * 0.25f;
        return x;
    }
};
