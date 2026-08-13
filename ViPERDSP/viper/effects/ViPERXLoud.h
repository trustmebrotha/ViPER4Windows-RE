#pragma once

#include "../utils/BiquadF.h"
#include "../utils/IIR_NOrder_BW_LH.h"
#include "../utils/LookaheadLimiter.h"
#include <array>

// ViPER XLOUD (reconstructed, engine v4).
//
// Original V4A "XLOUD" is described as an "Auditory Protection System" that
// raises perceived loudness on small speakers without clipping or ear fatigue.
// This reconstruction uses three-band AGC (low/mid/high) with slow
// attack/release feeding a professional-style LOOKAHEAD limiter.
//
// v4 upgrade: the output stage is now a true lookahead limiter (audio delayed
// ~5 ms while the gain-control envelope sees peaks early) instead of a plain
// tanh soft limiter. Transients are caught before they reach the output, so
// loudness is raised without clicks, overshoot, or pumping.
//
// v3 upgrades retained: 4th-order Linkwitz-Riley crossover (flat sum, no
// spectral gaps), true dry/wet mix, sample-rate attack/release (50/300 ms).
//
//   - strength: 0..100  master wet amount
//   - max_gain: 0..100  ceiling of AGC gain (dB scaled)

class ViPERXLoud {
public:
    ViPERXLoud();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetSamplingRate(uint32_t sampling_rate);
    void SetStrength(uint32_t strength); // 0..100
    void SetMaxGain(uint32_t max_gain);   // 0..100

private:
    void Configure();

    struct ChannelBands {
        IIR_NOrder_BW_LH lp_low{4};      // LP4 @ 250 Hz
        IIR_NOrder_BW_LH lp_mid_top{4};  // LP4 @ 2500 Hz
        float env[3] = {0.0f, 0.0f, 0.0f};
        float gain[3] = {1.0f, 1.0f, 1.0f};
    };

    bool enable_;
    uint32_t sampling_rate_;
    uint32_t strength_; // 0..100
    uint32_t max_gain_; // 0..100

    float wet_;          // true dry/wet from strength
    float dry_;
    float attack_coef_;
    float release_coef_;
    float max_linear_;   // AGC gain ceiling (linear)

    std::array<ChannelBands, 2> ch_;
    LookaheadLimiter limiter_;
};
