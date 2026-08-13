#include "ViPERDistortion.h"
#include "../constants.h"
#include <algorithm>

namespace {
float P(const float p) { return std::clamp(p, 0.0f, 100.0f) / 100.0f; }

double SoftClip(double x) {
    // tanh-style soft saturation, normalised so small signals pass clean.
    return std::tanh(x);
}

double HardClip(double x) {
    // Foldback distortion.
    const double t = 1.0;
    if (x > t) return std::fabs(std::fmod(x + t, 4.0 * t) - 2.0 * t) - t;
    if (x < -t) return -std::fabs(std::fmod(x - t, 4.0 * t) - 2.0 * t) + t;
    return x;
}

double Cubic(double x) { return x - x * x * x / 3.0; }

} // namespace

double ViPERDistortion::Shape(double x, uint32_t type) {
    switch (type) {
        case 1: return HardClip(x);
        case 2: return Cubic(x);
        default: return SoftClip(x);
    }
}

ViPERDistortion::ViPERDistortion() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    type_(0),
    drive_(0),
    tone_(100),
    mix_(100),
    pre_gain_(1.0f),
    wet_(1.0f),
    dry_(0.0f) {
    Configure();
}

void ViPERDistortion::Configure() {
    pre_gain_ = 1.0f + P(static_cast<float>(drive_)) * 19.0f; // up to 20x
    wet_ = P(static_cast<float>(mix_));
    dry_ = 1.0f - wet_;

    // Tone: map 0..100 -> cutoff 1.5k .. 0.95*Nyquist (NOT Nyquist itself,
    // which degenerates the biquad coefficients and makes the filter unstable).
    const float s = static_cast<float>(sampling_rate_);
    const float t = P(static_cast<float>(tone_));
    const float nyq = s * 0.5f;
    const float cutoff = 1500.0f + t * (nyq * 0.95f - 1500.0f);
    oversampler_.Configure(sampling_rate_);
    for (int i = 0; i < 2; i++) {
        tone_filter_[i].RefreshFilter(
            BiquadF::LOW_PASS, 0.0f, cutoff, s, 0.707f, false
        );
        pre_hp_[i].RefreshFilter(
            BiquadF::HIGH_PASS, 0.0f, 120.0f, s, 0.707f, false
        );
        post_lp_[i].RefreshFilter(
            BiquadF::LOW_PASS, 0.0f, 8000.0f, s, 0.707f, false
        );
    }
}

void ViPERDistortion::Process(float *samples, const uint32_t size) {
    if (!enable_ || mix_ == 0) return;

    float up[4];
    for (uint32_t i = 0; i < size; i++) {
        const float in_l = samples[2 * i];
        const float in_r = samples[2 * i + 1];

        // Pre-emphasis: 120 Hz HP removes bass mud before the shaper so the
        // low end doesn't over-drive the curve.
        const float pre_l = pre_hp_[0].ProcessSample(in_l);
        const float pre_r = pre_hp_[1].ProcessSample(in_r);

        // 2x oversample: interpolate, shape at 2x, then anti-alias decimate.
        oversampler_.UpsampleFrame(pre_l, pre_r, up);
        for (int k = 0; k < 4; k++) {
            up[k] = static_cast<float>(
                Shape(static_cast<double>(up[k]) * pre_gain_, type_)
            );
        }
        float shaped_l, shaped_r;
        oversampler_.DownsampleFrame(up, shaped_l, shaped_r);

        // De-emphasis: 8 kHz LP tames harsh upper harmonics after shaping,
        // then the user tone filter sets the final voicing.
        const float deem_l = post_lp_[0].ProcessSample(shaped_l);
        const float deem_r = post_lp_[1].ProcessSample(shaped_r);
        const float toned_l = tone_filter_[0].ProcessSample(deem_l);
        const float toned_r = tone_filter_[1].ProcessSample(deem_r);

        samples[2 * i] = in_l * dry_ + toned_l * wet_;
        samples[2 * i + 1] = in_r * dry_ + toned_r * wet_;
    }
}

void ViPERDistortion::Reset() {
    for (auto &t : tone_filter_) t.Reset();
    for (auto &h : pre_hp_) h.Reset();
    for (auto &l : post_lp_) l.Reset();
    oversampler_.Reset();
    Configure();
}

void ViPERDistortion::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (!enable_) Reset();
        enable_ = enable;
    }
}

void ViPERDistortion::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        Reset();
    }
}

void ViPERDistortion::SetType(const uint32_t type) {
    if (type_ != type) {
        type_ = type;
        Configure();
    }
}

void ViPERDistortion::SetDrive(const uint32_t drive) {
    if (drive_ != drive) {
        drive_ = drive;
        Configure();
    }
}

void ViPERDistortion::SetTone(const uint32_t tone) {
    if (tone_ != tone) {
        tone_ = tone;
        Configure();
    }
}

void ViPERDistortion::SetMix(const uint32_t mix) {
    if (mix_ != mix) {
        mix_ = mix;
        Configure();
    }
}
