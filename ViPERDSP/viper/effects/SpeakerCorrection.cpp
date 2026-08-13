#include "SpeakerCorrection.h"
#include "../constants.h"

SpeakerCorrection::SpeakerCorrection() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    hp_cutoff_(80u),
    lp_cutoff_(13500u),
    bp_center_(420u),
    bp_q_(3.88f) {
    Reset();
}

void SpeakerCorrection::Process(float *samples, const uint32_t size) {
    if (!enable_) return;

    for (uint32_t i = 0; i < size * 2; i += 2) {
        const float in_l = samples[i];
        const float in_r = samples[i + 1];

        // Corrected path: band-limit + presence.
        float out_l = low_pass_[0].ProcessSample(in_l);
        out_l = high_pass_[0].ProcessSample(out_l);
        out_l *= 0.5f;
        // FIX: band-pass processes the ORIGINAL input, not the halved output.
        out_l += band_pass_[0].ProcessSample(in_l);
        samples[i] = out_l;

        float out_r = low_pass_[1].ProcessSample(in_r);
        out_r = high_pass_[1].ProcessSample(out_r);
        out_r *= 0.5f;
        out_r += band_pass_[1].ProcessSample(in_r);
        samples[i + 1] = out_r;
    }
}

void SpeakerCorrection::Reset() {
    low_pass_[0].Reset();
    low_pass_[1].Reset();
    band_pass_[0].Reset();
    band_pass_[1].Reset();
    high_pass_[0].Reset();
    high_pass_[1].Reset();

    RefreshHighPass();
    RefreshLowPass();
    RefreshBandPass();
}

void SpeakerCorrection::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (enable) Reset();
        enable_ = enable;
    }
}

void SpeakerCorrection::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        Reset();
    }
}

void SpeakerCorrection::SetHighPassCutoff(const uint32_t value) {
    if (hp_cutoff_ != value) {
        hp_cutoff_ = value;
        RefreshHighPass();
    }
}

void SpeakerCorrection::SetLowPassCutoff(const uint32_t value) {
    if (lp_cutoff_ != value) {
        lp_cutoff_ = value;
        RefreshLowPass();
    }
}

void SpeakerCorrection::SetBandPassCenter(const uint32_t value) {
    if (bp_center_ != value) {
        bp_center_ = value;
        RefreshBandPass();
    }
}

void SpeakerCorrection::SetBandPassQ(const float value) {
    if (bp_q_ != value) {
        bp_q_ = value;
        RefreshBandPass();
    }
}

void SpeakerCorrection::RefreshHighPass() {
    const float s = static_cast<float>(sampling_rate_);
    high_pass_[0].RefreshFilter(
        BiquadF::HIGH_PASS, 0.0f, static_cast<float>(hp_cutoff_), s, 1.0f, false
    );
    high_pass_[1].RefreshFilter(
        BiquadF::HIGH_PASS, 0.0f, static_cast<float>(hp_cutoff_), s, 1.0f, false
    );
}

void SpeakerCorrection::RefreshLowPass() {
    const float s = static_cast<float>(sampling_rate_);
    low_pass_[0].RefreshFilter(
        BiquadF::LOW_PASS, 0.0f, static_cast<float>(lp_cutoff_), s, 1.0f, false
    );
    low_pass_[1].RefreshFilter(
        BiquadF::LOW_PASS, 0.0f, static_cast<float>(lp_cutoff_), s, 1.0f, false
    );
}

void SpeakerCorrection::RefreshBandPass() {
    const float s = static_cast<float>(sampling_rate_);
    band_pass_[0].RefreshFilter(
        BiquadF::BAND_PASS, 0.0f, static_cast<float>(bp_center_), s, bp_q_, false
    );
    band_pass_[1].RefreshFilter(
        BiquadF::BAND_PASS, 0.0f, static_cast<float>(bp_center_), s, bp_q_, false
    );
}
