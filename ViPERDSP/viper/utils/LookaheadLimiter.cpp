#include "LookaheadLimiter.h"
#include <algorithm>
#include <cmath>

LookaheadLimiter::LookaheadLimiter() :
    sampling_rate_(44100),
    threshold_(0.9f),
    lookahead_(220),
    delay_pos_(0),
    env_l_(0.0f),
    env_r_(0.0f),
    gain_l_(1.0f),
    gain_r_(1.0f),
    attack_coef_(0.0f),
    release_coef_(0.0f) {
    Configure(44100);
}

void LookaheadLimiter::Configure(const uint32_t sampling_rate) {
    sampling_rate_ = sampling_rate;
    // Attack ~1 ms, release ~150 ms (program-appropriate ballistics).
    const float sr = static_cast<float>(sampling_rate_);
    attack_coef_ = 1.0f - std::exp(-1.0f / (sr * 0.001f));
    release_coef_ = 1.0f - std::exp(-1.0f / (sr * 0.150f));

    if (delay_l_.size() != lookahead_) {
        delay_l_.assign(lookahead_, 0.0f);
        delay_r_.assign(lookahead_, 0.0f);
        delay_pos_ = 0;
    }
}

void LookaheadLimiter::Reset() {
    std::fill(delay_l_.begin(), delay_l_.end(), 0.0f);
    std::fill(delay_r_.begin(), delay_r_.end(), 0.0f);
    delay_pos_ = 0;
    env_l_ = 0.0f;
    env_r_ = 0.0f;
    gain_l_ = 1.0f;
    gain_r_ = 1.0f;
}

void LookaheadLimiter::SetThresholdPercent(const uint32_t percent) {
    const float p = std::clamp(static_cast<float>(percent), 0.0f, 100.0f) / 100.0f;
    // 0 -> -18 dBFS, 100 -> -0.1 dBFS.
    const float db = -18.0f + 17.9f * p;
    threshold_ = std::pow(10.0f, db / 20.0f);
}

void LookaheadLimiter::SetLookaheadPercent(const uint32_t percent) {
    const float p = std::clamp(static_cast<float>(percent), 0.0f, 100.0f) / 100.0f;
    const float ms = 1.0f + 9.0f * p; // 1..10 ms
    lookahead_ = static_cast<uint32_t>(sampling_rate_ * ms * 0.001f);
    if (lookahead_ < 2) lookahead_ = 2;
    delay_l_.assign(lookahead_, 0.0f);
    delay_r_.assign(lookahead_, 0.0f);
    delay_pos_ = 0;
}

void LookaheadLimiter::Process(float *samples, const uint32_t size) {
    for (uint32_t i = 0; i < size; i++) {
        float &l = samples[2 * i];
        float &r = samples[2 * i + 1];

        // --- Gain control path (NOT delayed): peak detect + ballistics ---
        const float a_l = std::fabs(l);
        const float a_r = std::fabs(r);

        // Envelope: fast attack, slow release (peak detector).
        env_l_ = (a_l > env_l_) ? a_l : env_l_ + (a_l - env_l_) * release_coef_;
        env_r_ = (a_r > env_r_) ? a_r : env_r_ + (a_r - env_r_) * release_coef_;

        // Static gain curve: ratio=inf limiter above threshold.
        const float target_l = (env_l_ > threshold_) ? threshold_ / env_l_ : 1.0f;
        const float target_r = (env_r_ > threshold_) ? threshold_ / env_r_ : 1.0f;

        // Ballistics on the gain (attack fast, release slow).
        const float new_gain_l = target_l < gain_l_
                                     ? gain_l_ + (target_l - gain_l_) * attack_coef_
                                     : gain_l_ + (target_l - gain_l_) * release_coef_;
        const float new_gain_r = target_r < gain_r_
                                     ? gain_r_ + (target_r - gain_r_) * attack_coef_
                                     : gain_r_ + (target_r - gain_r_) * release_coef_;
        gain_l_ = new_gain_l;
        gain_r_ = new_gain_r;

        // --- Audio path: push into delay, pop the delayed sample ---
        const float delayed_l = delay_l_[delay_pos_];
        const float delayed_r = delay_r_[delay_pos_];
        delay_l_[delay_pos_] = l;
        delay_r_[delay_pos_] = r;
        delay_pos_ = (delay_pos_ + 1) % lookahead_;

        l = delayed_l * gain_l_;
        r = delayed_r * gain_r_;
    }
}
