#pragma once

#include "../utils/BiquadF.h"
#include <array>

// Parametric EQ (pro, engine v6.6): up to 8 independent RBJ biquad bands
// with arbitrary frequency / Q / gain (peak, low-shelf, high-shelf, LP, HP).
// Uses BiquadF (float + denormal flush) so it runs fast on ARMv7 too.
class ParametricEq {
public:
    ParametricEq();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    // bands: up to 8 entries; count = number of active bands (0..8)
    void SetBands(
        const int *types, const float *freqs, const float *qs,
        const float *gains_db, uint32_t count
    );
    void SetSamplingRate(uint32_t sampling_rate);

private:
    void RefreshFilters();

    bool enable_;
    uint32_t sampling_rate_;
    uint32_t band_count_;

    int types_[8];
    float freqs_[8];
    float qs_[8];
    float gains_db_[8];

    // 2 biquads per band (L/R), up to 8 bands = 16 biquads.
    std::array<BiquadF, 16> biquads_;
};
