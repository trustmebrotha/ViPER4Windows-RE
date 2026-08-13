#include "StereoImager.h"
#include "../constants.h"

StereoImager::StereoImager() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    lp8_{IIR_NOrder_BW_LH(8), IIR_NOrder_BW_LH(8), IIR_NOrder_BW_LH(8), IIR_NOrder_BW_LH(8)} {
    band_widths_[0] = 1.0f;
    band_widths_[1] = 1.0f;
    band_widths_[2] = 1.0f;

    crossover_freqs_[0] = 200.0f;
    crossover_freqs_[1] = 4000.0f;

    ConfigureCrossovers();
}

void StereoImager::Process(float *samples, const uint32_t size) {
    if (!enable_) return;
    if (size == 0) return;

    const uint32_t frames = size;
    const float f0 = crossover_freqs_[0];
    const float f1 = crossover_freqs_[1];

    for (uint32_t i = 0; i < frames; i++) {
        const float l = samples[2 * i];
        const float r = samples[2 * i + 1];

        // Complementary LR-8 split (flat sum, no gaps).
        const float low = FilterLH(lp8_[0], l);
        const float low_r = FilterLH(lp8_[1], r);
        const float top = FilterLH(lp8_[2], l);
        const float top_r = FilterLH(lp8_[3], r);
        const float mid = top - low;
        const float mid_r = top_r - low_r;
        const float high = l - top;
        const float high_r = r - top_r;

        // Per-band mid/side width processing.
        const float low_mid = (low + low_r) * 0.5f;
        const float low_side = (low - low_r) * 0.5f * band_widths_[0];
        const float mid_mid = (mid + mid_r) * 0.5f;
        const float mid_side = (mid - mid_r) * 0.5f * band_widths_[1];
        const float high_mid = (high + high_r) * 0.5f;
        const float high_side = (high - high_r) * 0.5f * band_widths_[2];

        samples[2 * i] = (low_mid + low_side) + (mid_mid + mid_side) + (high_mid + high_side);
        samples[2 * i + 1] = (low_mid - low_side) + (mid_mid - mid_side) + (high_mid - high_side);
    }
}

void StereoImager::Reset() {
    for (auto &lp : lp8_) lp.Mute();
    ConfigureCrossovers();
}

void StereoImager::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (enable) Reset();
        enable_ = enable;
    }
}

void StereoImager::SetLowWidth(const float value) {
    band_widths_[0] = value / 100.0f;
}

void StereoImager::SetMidWidth(const float value) {
    band_widths_[1] = value / 100.0f;
}

void StereoImager::SetHighWidth(const float value) {
    band_widths_[2] = value / 100.0f;
}

void StereoImager::SetLowCrossover(const float value) {
    if (crossover_freqs_[0] != value) {
        crossover_freqs_[0] = value;
        ConfigureCrossovers();
    }
}

void StereoImager::SetHighCrossover(const float value) {
    if (crossover_freqs_[1] != value) {
        crossover_freqs_[1] = value;
        ConfigureCrossovers();
    }
}

void StereoImager::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        ConfigureCrossovers();
    }
}

void StereoImager::ConfigureCrossovers() {
    for (uint32_t c = 0; c < kNumCrossovers; c++) {
        const float freq = crossover_freqs_[c];
        lp8_[c * 2].SetLPF(freq, sampling_rate_);
        lp8_[c * 2 + 1].SetLPF(freq, sampling_rate_);
    }
}
