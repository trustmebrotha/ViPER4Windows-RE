#pragma once

// EqualLoudness: ISO 226:2003 normal equal-loudness-level contour compensation.
//
// Rationale (from research, not assumption):
//   The human ear is less sensitive to lows and highs at low playback levels
//   (Fletcher-Munson / ISO 226). A "loudness" compensation filter boosts bass
//   and treble as volume drops so the perceived frequency balance stays close
//   to the balance heard at reference level. This is a genuine psychoacoustic
//   feature that almost no Android EQ has (Wavelet ships a crude fixed-curve
//   approximation; we implement the real ISO 226:2003 29-point table).
//
// Design:
//   - ISO 226:2003 table (f, af, Lu, Tf) -> Lp(phon) via the standard formula
//     (sparafucile17 / dsprelated code snippet, widely cross-checked).
//   - Compensation gain at frequency f = Lp(phon_ref) - Lp(phon_play) , where
//     phon_ref is the reference (e.g. 80 phon) and phon_play is the current
//     playback loudness estimated from volume (app supplies 0..100 -> 40..90).
//   - The 29-point target curve is approximated by a small bank of biquads
//     (BiquadF, float + FTZ): 2 shelves + 3 peaks, cheap on ARMv7.
//   - strength (0..100) scales how much of the compensation is applied.
//
// Params (block 0x10350):
//   0x10350 enable (0/1)
//   0x10351 volume 0..100 (playback loudness estimate; app maps device volume)
//   0x10352 strength 0..100 (default 70)
//   0x10353 phon_ref 40..90 (default 80; reference loudness for full balance)

#include <cstdint>
#include <array>
#include "../utils/BiquadF.h"

class EqualLoudness {
public:
    EqualLoudness();

    void Process(float *buf, uint32_t frames);
    void SetEnabled(bool e) { enabled_ = e; }
    void SetSamplingRate(uint32_t sr) { if (sampling_rate_ != sr) { sampling_rate_ = sr; dirty_ = true; } }
    void SetVolume(int v) { volume_ = (v < 0 ? 0 : (v > 100 ? 100 : v)); dirty_ = true; }
    void SetStrength(int s) { strength_ = (s < 0 ? 0 : (s > 100 ? 100 : s)); dirty_ = true; }
    void SetPhonRef(int p) { phon_ref_ = (p < 40 ? 40 : (p > 90 ? 90 : p)); dirty_ = true; }
    void Reset();

private:
    void RefreshFilters();
    // ISO 226:2003 helpers (static data + math, no heap)
    static float IsoLp(float phon, int idx);
    void BuildTargetCurve(float *gains);   // 29-point compensation curve
    void FitBiquads(const float *gains);   // least-cost shelf/peak fitting

    bool enabled_ = false;
    uint32_t sampling_rate_ = 48000;
    int volume_ = 50;     // 0..100
    int strength_ = 70;   // 0..100
    int phon_ref_ = 80;   // 40..90
    bool dirty_ = true;

    static constexpr int kTable = 29;
    // per-channel filter bank
    std::array<BiquadF, 5> filt_l_;
    std::array<BiquadF, 5> filt_r_;

    friend struct EqualLoudnessTest;
};
