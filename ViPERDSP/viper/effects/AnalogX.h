#pragma once

#include "../utils/BiquadF.h"
#include "../utils/Oversampler2x.h"
#include <array>

// ViPER AnalogX (reconstructed, engine v6).
//
// V4A description: "Richer and warmer sound by simulating the sound signature
// of pure class A amplifier." Class-A amps are defined by a mild asymmetric
// nonlinearity whose dominant product is even-order (2nd) harmonics + gentle
// compression — "class-A asymmetry" (Sphinx console manual, Korneff harmonics).
//
// v6 changes:
//   - FIXED: removed the freq_range_ warm-up block that memset the whole
//     output to 0 for the first ~250 ms after enabling (old code lines
//     36-39) — the effect used to be silent right after you switched it on.
//   - The harmonic engine is now an explicit class-A asymmetric waveshaper
//     (tanh saturation + small quadratic even-harmonic term) instead of a
//     static Harmonic table.
//   - 2x oversampling so generated harmonics don't alias.
//   - All filters migrated from MultiBiquad (double) to BiquadF (float + FTZ)
//     for ARMv7 efficiency.
//
// Models select the drive character (3 gain/cutoff voicings, matching the
// original 3 processing models).
class AnalogX {
public:
    AnalogX();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetProcessingModel(int model);
    void SetSamplingRate(uint32_t sampling_rate);

private:
    void Configure();

    bool enable_;

    int processing_model_;
    uint32_t sampling_rate_;

    float drive_;
    float makeup_;

    Oversampler2x oversampler_;
    std::array<BiquadF, 2> high_pass_;  // 240 Hz HP (remove rumble before shaper)
    std::array<BiquadF, 2> low_pass_;   // voicing LP (per model)
    std::array<BiquadF, 2> peak_;       // 633 Hz presence
};
