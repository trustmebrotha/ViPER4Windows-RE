#include "AnalogX.h"
#include "../constants.h"
#include <algorithm>
#include <cmath>

namespace {

// Class-A asymmetric transfer function: saturating tanh (compression + odd
// harmonics) plus a quadratic term that injects even (2nd) harmonics — the
// "richer and warmer" signature. Output is level-matched by makeup_ and the
// downstream filters remove DC bias.
float ClassACurve(const float x, const float drive) {
    const float u = x * drive;
    const float tanh_u = std::tanh(u);
    const float quad = 0.22f * u * u;
    return tanh_u + quad;
}

} // namespace

AnalogX::AnalogX() :
    enable_(false),
    processing_model_(0),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    drive_(1.0f),
    makeup_(1.0f) {
    Configure();
}

void AnalogX::Configure() {
    static constexpr struct {
        float drive;
        float makeup;
        float cutoff;
    } models[] = {{0.9f, 1.4f, 19650.0f}, {1.4f, 1.15f, 18233.0f}, {2.2f, 0.85f, 16307.0f}};

    const int m = (processing_model_ >= 0 && processing_model_ <= 2) ? processing_model_ : 0;
    drive_ = models[m].drive;
    makeup_ = models[m].makeup;
    const float cutoff = models[m].cutoff;

    oversampler_.Configure(sampling_rate_);
    const float s = static_cast<float>(sampling_rate_);
    for (int i = 0; i < 2; i++) {
        high_pass_[i].RefreshFilter(BiquadF::HIGH_PASS, 0.0f, 240.0f, s, 0.717f, false);
        low_pass_[i].RefreshFilter(BiquadF::LOW_PASS, 0.0f, cutoff, s, 0.717f, false);
        peak_[i].RefreshFilter(BiquadF::PEAK, 0.58f, 633.0f, s, 6.28f, true);
    }
}

void AnalogX::Process(float *samples, const uint32_t size) {
    if (!enable_) return;

    float up[4];
    for (uint32_t i = 0; i < size; i++) {
        const float in_l = samples[2 * i];
        const float in_r = samples[2 * i + 1];

        // Pre HP: remove sub-bass rumble so it doesn't over-drive the curve.
        const float pre_l = high_pass_[0].ProcessSample(in_l);
        const float pre_r = high_pass_[1].ProcessSample(in_r);

        // Oversampled class-A shaping (2x), then anti-alias decimate.
        oversampler_.UpsampleFrame(pre_l, pre_r, up);
        for (int k = 0; k < 4; k++) {
            up[k] = ClassACurve(up[k], drive_);
        }
        float shaped_l, shaped_r;
        oversampler_.DownsampleFrame(up, shaped_l, shaped_r);

        // Voicing: LP + presence peak, then makeup gain for output level.
        const float out_l = peak_[0].ProcessSample(
            low_pass_[0].ProcessSample(shaped_l) * makeup_
        );
        const float out_r = peak_[1].ProcessSample(
            low_pass_[1].ProcessSample(shaped_r) * makeup_
        );

        samples[2 * i] = std::clamp(out_l, -4.0f, 4.0f);
        samples[2 * i + 1] = std::clamp(out_r, -4.0f, 4.0f);
    }
}

void AnalogX::Reset() {
    for (auto &h : high_pass_) h.Reset();
    for (auto &l : low_pass_) l.Reset();
    for (auto &p : peak_) p.Reset();
    oversampler_.Reset();
    Configure();
}

void AnalogX::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (enable) Reset();
        enable_ = enable;
    }
}

void AnalogX::SetProcessingModel(const int model) {
    if (processing_model_ != model) {
        processing_model_ = model;
        Configure();
    }
}

void AnalogX::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        Configure();
    }
}
