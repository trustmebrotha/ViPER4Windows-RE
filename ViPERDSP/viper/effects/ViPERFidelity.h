#pragma once

#include "../utils/BiquadF.h"
#include <array>

// ViPER Fidelity (reconstructed).
//
// The original V4A "ViPER Fidelity" is a licensed BBE process and cannot be
// reproduced bit-exact. This is a principled, STABLE reconstruction that
// captures the documented BBE behaviours:
//   1. Harmonic / presence restoration - a gentle, magnitude-limited
//      high-shelf "air" lift (where cheap transducers roll off) plus a
//      bounded soft-harmonic added under the dry signal. The harmonic stage
//      is deliberately a stateless tanh-based exciter (NOT the recursive
//      Harmonic util) so it cannot diverge to NaN on periodic input.
//   2. Dynamic (noise-gated) air: the shelf lift is only reduced near
//      silence, so quiet passages don't get a hiss boost.
//
// v6.21: REMOVED the all-pass "phase compensation" stage. Adding a
// phase-shifted copy to BOTH channels created a comb filter that cancelled
// ~1 kHz (measured gain 0.54 @ 1 kHz) — the "pressed/held back" symptom
// users reported. Air shelf + exciter are sufficient.
//
// Strength is a 0..100 (percent) control. Mode (0..100) now SHAPES the
// character: 0 = air/presence emphasis (strong shelf, low harmonic),
// 100 = harmonic/punch emphasis (strong exciter, moderate shelf).

class ViPERFidelity {
public:
    ViPERFidelity();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetSamplingRate(uint32_t sampling_rate);
    void SetStrength(uint32_t strength); // 0..100
    void SetMode(uint32_t mode);         // 0..100

private:
    void Configure();

    bool enable_;
    uint32_t sampling_rate_;
    uint32_t strength_; // 0..100
    uint32_t mode_;     // 0..100

    float harmonic_gain_;
    float air_gain_;

    std::array<BiquadF, 2> air_; // HIGH_SHELF ~6 kHz
    double air_env_;             // envelope follower for dynamic air
};
