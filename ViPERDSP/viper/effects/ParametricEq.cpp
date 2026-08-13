#include "ParametricEq.h"
#include "../constants.h"
#include <algorithm>
#include <cmath>

ParametricEq::ParametricEq() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    band_count_(0) {
    for (int i = 0; i < 8; i++) {
        types_[i] = 0;
        freqs_[i] = 1000.0f;
        qs_[i] = 0.707f;
        gains_db_[i] = 0.0f;
    }
    RefreshFilters();
}

void ParametricEq::Process(float *samples, const uint32_t size) {
    if (!enable_ || band_count_ == 0) return;

    for (uint32_t i = 0; i < size * 2; i++) {
        float x = samples[i];
        // Cascade all active bands (L and R share biquad indices 0..7 per channel)
        const uint32_t ch = i & 1u; // 0 = L, 1 = R
        for (uint32_t b = 0; b < band_count_ && b < 8; b++) {
            x = biquads_[ch * 8 + b].ProcessSample(x);
        }
        samples[i] = x;
    }
}

void ParametricEq::Reset() {
    for (auto &bq : biquads_) bq.Reset();
}

void ParametricEq::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (enable) Reset();
        enable_ = enable;
    }
}

void ParametricEq::SetBands(
    const int *types, const float *freqs, const float *qs,
    const float *gains_db, const uint32_t count
) {
    const uint32_t n = count > 8 ? 8 : count;
    band_count_ = n;
    for (uint32_t i = 0; i < n; i++) {
        types_[i] = types[i];
        freqs_[i] = freqs[i];
        qs_[i] = qs[i];
        gains_db_[i] = gains_db[i];
    }
    Reset();          // clear filter state (this also zeroes coeffs)
    RefreshFilters(); // then set the new coefficients
}

void ParametricEq::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        RefreshFilters();
    }
}

void ParametricEq::RefreshFilters() {
    for (uint32_t b = 0; b < 8; b++) {
        // map engine type -> BiquadF filter type
        BiquadF::FilterType ft;
        switch (types_[b]) {
            case 1: ft = BiquadF::LOW_SHELF; break;
            case 2: ft = BiquadF::HIGH_SHELF; break;
            case 3: ft = BiquadF::LOW_PASS; break;
            case 4: ft = BiquadF::HIGH_PASS; break;
            default: ft = BiquadF::PEAK; break;
        }
        const float freq = std::clamp(freqs_[b], 10.0f, sampling_rate_ * 0.45f);
        const float q = std::clamp(qs_[b], 0.1f, 18.0f);
        for (uint32_t ch = 0; ch < 2; ch++) {
            biquads_[ch * 8 + b].RefreshFilter(
                ft, gains_db_[b], freq, sampling_rate_, q, false
            );
        }
    }
}
