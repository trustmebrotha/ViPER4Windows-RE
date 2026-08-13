#include "ViPERXLoud.h"
#include "../constants.h"
#include <algorithm>
#include <cmath>

namespace {
float P(const float p) { return std::clamp(p, 0.0f, 100.0f) / 100.0f; }
} // namespace

ViPERXLoud::ViPERXLoud() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    strength_(0),
    max_gain_(50),
    wet_(0.0f),
    dry_(1.0f),
    attack_coef_(0.0f),
    release_coef_(0.0f),
    max_linear_(1.0f) {
    Configure();
}

void ViPERXLoud::Configure() {
    wet_ = P(static_cast<float>(strength_));
    dry_ = 1.0f - wet_;

    const float max_db = P(static_cast<float>(max_gain_)) * 12.0f; // up to +12 dB
    max_linear_ = std::pow(10.0f, max_db / 20.0f);
    max_linear_ = std::max(max_linear_, 1.0f);

    // AGC time constants: slow so it sounds like loudness, not pumping.
    const float sr = static_cast<float>(sampling_rate_);
    attack_coef_ = 1.0f - std::exp(-1.0f / (sr * 0.05f));  // 50 ms attack
    release_coef_ = 1.0f - std::exp(-1.0f / (sr * 0.30f)); // 300 ms release

    // Output limiter: lookahead ~5 ms, ceiling just below 0 dBFS.
    limiter_.Configure(sampling_rate_);
    limiter_.SetLookaheadPercent(44); // ~5 ms
    limiter_.SetThresholdPercent(96); // ~ -0.8 dBFS

    const float s = static_cast<float>(sampling_rate_);
    for (auto &c : ch_) {
        // Complementary 4th-order split, flat sum, no gaps:
        //   low = LP4(250)
        //   mid = LP4(2500) - LP4(250)
        //   high = x - LP4(2500)
        c.lp_low.SetLPF(250.0f, sampling_rate_);
        c.lp_mid_top.SetLPF(2500.0f, sampling_rate_);
    }
}

void ViPERXLoud::Process(float *samples, const uint32_t size) {
    if (!enable_ || strength_ == 0) return;

    const float gate = wet_;

    for (uint32_t i = 0; i < size; i++) {
        for (int ch = 0; ch < 2; ch++) {
            float &s = samples[2 * i + ch];
            ChannelBands &cb = ch_[ch];
            const float x = s;

            // Split into complementary bands (4th-order, flat sum).
            const float low = FilterLH(cb.lp_low, x);
            const float top = FilterLH(cb.lp_mid_top, x);
            const float mid = top - low;
            const float high = x - top;

            const float bands[3] = {low, mid, high};
            float out = 0.0f;
            for (int b = 0; b < 3; b++) {
                const float level = std::fabs(bands[b]) + 1e-6f;
                auto &env = cb.env[b];
                const float coef = level > env ? attack_coef_ : release_coef_;
                env += (level - env) * coef;
                // Desired gain to bring band to target, capped at max_linear_.
                float desired = max_linear_ / env;
                desired = std::min(desired, max_linear_);
                desired = std::max(desired, 1.0f);
                // Smooth gain with the same time constants (no zipper).
                auto &g = cb.gain[b];
                const float gcoef = desired > g ? attack_coef_ : release_coef_;
                g += (desired - g) * gcoef;
                out += bands[b] * g;
            }

            // True dry/wet blend.
            s = x * dry_ + out * gate;
        }
    }

    // Output stage: professional lookahead limiter (catches transients
    // before they reach the output, no overshoot / no clicks).
    limiter_.Process(samples, size);
}

void ViPERXLoud::Reset() {
    for (auto &c : ch_) {
        c.lp_low.Mute();
        c.lp_mid_top.Mute();
        for (int b = 0; b < 3; b++) {
            c.env[b] = 0.0f;
            c.gain[b] = 1.0f;
        }
    }
    limiter_.Reset();
    Configure();
}

void ViPERXLoud::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (!enable_) Reset();
        enable_ = enable;
    }
}

void ViPERXLoud::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        Reset();
    }
}

void ViPERXLoud::SetStrength(const uint32_t strength) {
    if (strength_ != strength) {
        strength_ = strength;
        Configure();
    }
}

void ViPERXLoud::SetMaxGain(const uint32_t max_gain) {
    if (max_gain_ != max_gain) {
        max_gain_ = max_gain;
        Configure();
    }
}
