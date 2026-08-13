#pragma once

#include "../utils/IIR_NOrder_BW_LH.h"
#include "FETCompressor.h"
#include <array>
#include <vector>

// ViPER Multiband Compressor (reconstructed, engine v6).
//
// Splits into 3 or 5 bands, each with an independent FET-style compressor, then
// sums back. v6 upgrade: the crossover split is now a complementary 8th-order
// Butterworth cascade (IIR_NOrder_BW_LH order 8, 48 dB/oct) — replacing the
// old 2x-cascaded 2nd-order MultiBiquad double biquads. Bands are built as:
//     band0 = LP8(f0)
//     bandN = LP8(fN) - LP8(fN-1)     (for interior bands)
//     bandLast = x - LP8(fLast)
// which sums EXACTLY flat with no spectral gaps (same proven complementary
// structure as XLOUD / StereoImager).
//
// Compressors are FETCompressor per band (already professional-grade: adaptive
// attack/release, crest, soft knee) — unchanged.
class MultibandCompressor {
public:
    static constexpr uint32_t kMaxBands = 5;
    static constexpr uint32_t kMaxCrossovers = 4;

    MultibandCompressor();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetBandCount(uint32_t count);
    void SetCrossoverFrequency(uint32_t index, float frequency);
    void SetSamplingRate(uint32_t sampling_rate);

    void SetBandEnable(uint32_t band, bool enable);
    void SetBandThreshold(uint32_t band, float value);
    void SetBandRatio(uint32_t band, float value);
    void SetBandKnee(uint32_t band, float value);
    void SetBandKneeAuto(uint32_t band, bool enable);
    void SetBandGain(uint32_t band, float value);
    void SetBandGainAuto(uint32_t band, bool enable);
    void SetBandAttack(uint32_t band, float value);
    void SetBandAttackAuto(uint32_t band, bool enable);
    void SetBandRelease(uint32_t band, float value);
    void SetBandReleaseAuto(uint32_t band, bool enable);
    void SetBandKneeMulti(uint32_t band, float value);
    void SetBandMaxAttack(uint32_t band, float value);
    void SetBandMaxRelease(uint32_t band, float value);
    void SetBandCrest(uint32_t band, float value);
    void SetBandAdapt(uint32_t band, float value);
    void SetBandNoClip(uint32_t band, bool enable);

private:
    bool enable_;

    uint32_t sampling_rate_;
    uint32_t band_count_;

    std::array<float, kMaxCrossovers> crossover_freqs_;

    // LP8 per crossover, per channel: index c*2 (L) and c*2+1 (R).
    std::array<IIR_NOrder_BW_LH, kMaxCrossovers * 2> lp8_;

    std::array<FETCompressor, kMaxBands> compressors_;

    std::array<std::vector<float>, kMaxBands> band_buffers_;

    void ConfigureCrossovers();
};
