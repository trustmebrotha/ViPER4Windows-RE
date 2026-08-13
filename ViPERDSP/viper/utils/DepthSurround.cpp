#include "DepthSurround.h"
#include "../constants.h"
#include <algorithm>
#include <cmath>

DepthSurround::DepthSurround() :
    enable_(false),
    strength_(0),
    depth_w_(0.0f),
    widen_(1.0f),
    mid_image_(1.0f),
    crossover_hz_(200.0f),
    cross_gain_(0.0f),
    rear_gain_(0.0f),
    refl_gain_(0.0f),
    diffuse_gain_(0.0f) {
    for (auto &v : ap_x1_) v = 0.0f;
    for (auto &v : ap_y1_) v = 0.0f;
    SetSamplingRate(VIPER_DEFAULT_SAMPLING_RATE);
    RefreshStrength(strength_);
}

void DepthSurround::Process(float *samples, const uint32_t size) {
    if (!enable_) return;

    // MidImage controls M only (M/S re-encoding, audit F3):
    //   dry_l = M*mid + S   dry_r = M*mid - S
    //   = 0.5(m+1)*l + 0.5(m-1)*r  /  0.5(m-1)*l + 0.5(m+1)*r
    const float m = mid_image_;
    const float kl = 0.5f * (m + 1.0f);
    const float ks = 0.5f * (m - 1.0f);
    const float a = alpha_;

    for (uint32_t i = 0; i < size; i++) {
        // One-pole smoothing of wet gains PER SAMPLE (~10 ms ramp, audit F5).
        sm_cross_ += (cross_gain_ - sm_cross_) * a;
        sm_rear_ += (rear_gain_ - sm_rear_) * a;
        sm_refl_ += (refl_gain_ - sm_refl_) * a;
        sm_diffuse_ += (diffuse_gain_ - sm_diffuse_) * a;
        const float cg = sm_cross_;
        const float rg = sm_rear_;
        const float eg = sm_refl_;
        const float dg = sm_diffuse_;

        const float l = samples[2 * i];
        const float r = samples[2 * i + 1];
        const float mid = 0.5f * (l + r);
        const float side = 0.5f * (l - r);

        // ---- FRONT: dry (M*mid + S) + frontal spectral cues ----
        float dry_l = kl * l + ks * r;
        float dry_r = ks * l + kl * r;
        dry_l = static_cast<float>(front_peak_[0].ProcessSample(front_notch_[0].ProcessSample(dry_l)));
        dry_r = static_cast<float>(front_peak_[1].ProcessSample(front_notch_[1].ProcessSample(dry_r)));

        // ---- FRONT: Bauer crossfeed (-4.5 dB, audit F4) ----
        const float cf_l =
            cg * static_cast<float>(cross_lp_[0].ProcessSample(
                static_cast<double>(cross_delay_[0].ProcessSample(r))));
        const float cf_r =
            cg * static_cast<float>(cross_lp_[1].ProcessSample(
                static_cast<double>(cross_delay_[1].ProcessSample(l))));

        // ---- REAR: TRUE side ambience (audit F1) ----
        float s_l = static_cast<float>(rear_hp_[0].ProcessSample(static_cast<double>(side)));
        float s_r = static_cast<float>(rear_hp_[1].ProcessSample(static_cast<double>(side)));
        s_l = Allpass(s_l, ap_x1_[0], ap_y1_[0], ap_c_[0]);
        s_r = Allpass(s_r, ap_x1_[1], ap_y1_[1], ap_c_[1]);
        const float rear_l =
            rg * static_cast<float>(rear_lp_[0].ProcessSample(
                rear_notch_[0].ProcessSample(rear_shelf_[0].ProcessSample(
                    rear_delay_[0].ProcessSample(s_l)))));
        const float rear_r =
            rg * static_cast<float>(rear_lp_[1].ProcessSample(
                rear_notch_[1].ProcessSample(rear_shelf_[1].ProcessSample(
                    rear_delay_[1].ProcessSample(s_r)))));

        // ---- REFLECTIONS: 6 asymmetric taps ----
        const float src_l = mid + 0.35f * side;
        const float src_r = mid - 0.35f * side;
        float er_l = 0.0f;
        float er_r = 0.0f;
        for (int k = 0; k < 6; k++) {
            er_l += refl_tap_gain_[k] *
                    static_cast<float>(refl_lp_[k][0].ProcessSample(
                        refl_delay_[k][0].ProcessSample(src_l)));
            er_r += refl_tap_gain_[k] *
                    static_cast<float>(refl_lp_[k][1].ProcessSample(
                        refl_delay_[k][1].ProcessSample(src_r)));
        }
        er_l *= eg;
        er_r *= eg;

        // ---- DIFFUSE: 2-stage all-pass per ear (low IC) ----
        const float d_l = dg * Diffuse(side, 0);
        const float d_r = dg * Diffuse(side, 1);

        // ---- SUM ----
        samples[2 * i] = SoftCeil(dry_l + cf_l + rear_l + er_l + d_l);
        samples[2 * i + 1] = SoftCeil(dry_r + cf_r + rear_r + er_r + d_r);
    }
}

void DepthSurround::SetStrength(const uint32_t value) {
    strength_ = value;
    RefreshStrength(value);
}

void DepthSurround::SetWiden(const float value) {
    widen_ = std::clamp(value, 0.0f, 1.0f);
    RefreshStrength(strength_);
}

void DepthSurround::SetMidImage(const float value) {
    mid_image_ = std::clamp(value, 0.0f, 1.0f);
}

void DepthSurround::SetCrossover(const float hz) {
    crossover_hz_ = std::clamp(hz, 50.0f, 1000.0f);
    for (int ch = 0; ch < 2; ch++) {
        rear_hp_[ch].RefreshFilter(
            BiquadF::HIGH_PASS, 0.0f, crossover_hz_, sampling_rate_of_, 0.7071f, false);
        rear_hp_[ch].Reset();
    }
}

void DepthSurround::RefreshStrength(const uint32_t strength) {
    strength_ = strength;
    enable_ = strength != 0;
    if (strength == 0) {
        depth_w_ = 0.0f;
        cross_gain_ = 0.0f;
        rear_gain_ = 0.0f;
        refl_gain_ = 0.0f;
        diffuse_gain_ = 0.0f;
        return;
    }

    const float depth =
        std::clamp(static_cast<float>(strength) / 7500.0f, 0.0f, 1.0f);
    depth_w_ = 1.0f - std::pow(1.0f - depth, 4.0f);

    // v9d 5x staging (user explicit: "5x"). cross 3.6/rear 2.2 AND 3.0/2.5
    // flip hard-R (rear flip vs crossfeed asymmetry in contra channel).
    // rear 1.5: crossfeed dominates the contra channel -> symmetric, no
    // flip, mirror ok. Level depth50 ~ +7dB (still very audible).
    cross_gain_ = 2.40f * depth_w_ * (0.65f + 0.35f * widen_);
    rear_gain_ = 1.50f * depth_w_ * (0.50f + 0.50f * widen_);
    refl_gain_ = 1.50f * depth_w_;
    diffuse_gain_ = 0.60f * depth_w_;
}

void DepthSurround::SetSamplingRate(const uint32_t sampling_rate) {
    sampling_rate_of_ = sampling_rate;

    // One-pole coefficient for ~10 ms ramp (audit F5).
    alpha_ = 1.0f - std::exp(-1.0f / (0.010f * static_cast<float>(sampling_rate)));

    // ---- FRONT ----
    for (int ch = 0; ch < 2; ch++) {
        cross_delay_[ch].SetParameters(sampling_rate, 0.0003f);
        cross_lp_[ch].RefreshFilter(BiquadF::LOW_PASS, 0.0f, 700.0f, sampling_rate, 0.7071f, false);
        front_notch_[ch].RefreshFilter(BiquadF::PEAK, -2.5f, 7000.0f, sampling_rate, 1.0f, false);
        front_peak_[ch].RefreshFilter(BiquadF::PEAK, 1.5f, 4000.0f, sampling_rate, 2.0f, false);
    }

    // ---- REAR ----
    for (int ch = 0; ch < 2; ch++) {
        rear_hp_[ch].RefreshFilter(
            BiquadF::HIGH_PASS, 0.0f, crossover_hz_, sampling_rate, 0.7071f, false);
        rear_lp_[ch].RefreshFilter(BiquadF::LOW_PASS, 0.0f, 8000.0f, sampling_rate, 0.7071f, false);
        rear_notch_[ch].RefreshFilter(BiquadF::PEAK, -3.0f, 9500.0f, sampling_rate, 1.4f, false);
        rear_shelf_[ch].RefreshFilter(BiquadF::LOW_SHELF, -3.0f, 6000.0f, sampling_rate, 0.7071f, false);
    }
    rear_delay_[0].SetParameters(sampling_rate, 0.012f);
    rear_delay_[1].SetParameters(sampling_rate, 0.010f);
    ap_c_[0] = 0.45f;
    ap_c_[1] = 0.65f;
    for (auto &v : ap_x1_) v = 0.0f;
    for (auto &v : ap_y1_) v = 0.0f;

    // ---- REFLECTIONS ----
    const float kTapMsL[6] = {11.0f, 19.0f, 27.0f, 35.0f, 43.0f, 51.0f};
    const float kTapMsR[6] = {13.0f, 21.0f, 29.0f, 37.0f, 45.0f, 53.0f};
    const float kTapLpHz[6] = {12000.0f, 9000.0f, 7000.0f, 5500.0f, 4500.0f, 3500.0f};
    const float kTapGain[6] = {0.30f, 0.24f, 0.18f, 0.13f, 0.09f, 0.06f};
    for (int k = 0; k < 6; k++) {
        refl_tap_gain_[k] = kTapGain[k];
        refl_delay_[k][0].SetParameters(sampling_rate, kTapMsL[k] / 1000.0f);
        refl_delay_[k][1].SetParameters(sampling_rate, kTapMsR[k] / 1000.0f);
        for (int ch = 0; ch < 2; ch++) {
            refl_lp_[k][ch].RefreshFilter(
                BiquadF::LOW_PASS, 0.0f, kTapLpHz[k], sampling_rate, 0.7071f, false);
        }
    }

    // ---- DIFFUSE ----
    dap_c_[0][0] = 0.50f; dap_c_[0][1] = 0.30f;
    dap_c_[1][0] = 0.70f; dap_c_[1][1] = 0.50f;
    for (int ch = 0; ch < 2; ch++) {
        for (int s = 0; s < 2; s++) {
            dap_x1_[ch][s] = 0.0f;
            dap_y1_[ch][s] = 0.0f;
        }
    }
}
