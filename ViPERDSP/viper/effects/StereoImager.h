#pragma once

#include "../utils/IIR_NOrder_BW_LH.h"
#include <array>

// ViPER Stereo Imager (reconstructed, engine v6).
//
// Three-band mid/side stereo width control. Research (Rane Note 160,
// Linkwitz-Riley primer): the professional standard for crossover splitting is
// a Linkwitz-Riley alignment. v6 upgrades the old 2x-cascaded 2nd-order
// Butterworth biquads (which were double-precision MultiBiquad and only
// LR-4-ish) to a true 8th-order Butterworth cascade (IIR_NOrder_BW_LH, 48
// dB/oct). Bands are complementary:
//     low = LP8(f0)
//     mid = LP8(f1) - LP8(f0)
//     high = x - LP8(f1)
// so the sum is EXACTLY flat and there are no spectral gaps (same proven
// structure as the XLOUD engine).
//
// Each band applies a width factor to the SIDE component:
//     side *= width_b          (0 = mono, 1 = unchanged, >1 = wider)
// and the band is re-expanded. All filters are float (ARMv7 friendly).
class StereoImager {
public:
    StereoImager();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetLowWidth(float value);    // 0..200 (percent)
    void SetMidWidth(float value);    // 0..200
    void SetHighWidth(float value);   // 0..200
    void SetLowCrossover(float value);
    void SetHighCrossover(float value);
    void SetSamplingRate(uint32_t sampling_rate);

private:
    static constexpr uint32_t kNumBands = 3;
    static constexpr uint32_t kNumCrossovers = 2;

    void ConfigureCrossovers();

    bool enable_;
    uint32_t sampling_rate_;

    float band_widths_[kNumBands];
    float crossover_freqs_[kNumCrossovers];

    // LP8 filters for each crossover: [L channel, R channel].
    std::array<IIR_NOrder_BW_LH, kNumCrossovers * 2> lp8_;
};
