#pragma once

#include <cstdint>
#include <vector>

// Lookahead limiter (professional mastering-style).
//
// Why it is better than a plain tanh soft limiter:
//   - The audio path is delayed by `lookahead_ms` (e.g. 5 ms) while the gain
//     control signal is NOT delayed, so the envelope detector "sees" peaks
//     BEFORE they reach the output. Gain reduction therefore starts early and
//     the limiter never overshoots a transient (no click, no pumping).
//   - Gain smoothing uses fast attack / slow release derived from the sample
//     rate, giving transparent behaviour on program material.
//
// Processing model (per channel):
//   env = max(|x|, env*release)                 # peak detect, lookahead
//   gain = min(1, threshold / env)              # static curve (ratio = inf)
//   smoothed = attack/release on gain           # ballistics
//   out = delayed(x) * smoothed                 # apply to delayed audio
//
// Cheap: one delay line + one envelope per channel. Suits the ARMv7 target.
class LookaheadLimiter {
public:
    LookaheadLimiter();

    void Configure(uint32_t sampling_rate);
    void Reset();

    // Stereo interleaved, in-place.
    void Process(float *samples, uint32_t size);

    // 0..100 -> threshold from -0.1 dBFS down to -18 dBFS.
    void SetThresholdPercent(uint32_t percent);
    // 0..100 -> lookahead from 1 ms to 10 ms.
    void SetLookaheadPercent(uint32_t percent);

private:
    uint32_t sampling_rate_;
    float threshold_;      // linear (0.99 .. ~0.13)
    uint32_t lookahead_;   // samples

    std::vector<float> delay_l_;
    std::vector<float> delay_r_;
    uint32_t delay_pos_;

    float env_l_;
    float env_r_;
    float gain_l_;
    float gain_r_;
    float attack_coef_;
    float release_coef_;
};
