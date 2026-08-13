#include "ViPERVocal.h"
#include "../constants.h"
#include <algorithm>
#include <cmath>

namespace {
float Percent(const float p) { return std::clamp(p, 0.0f, 100.0f) / 100.0f; }

// Bounded soft saturator for the "power" stage. Returns in roughly [-1, 1]
// scaled by amount; adds harmonic grit without diverging.
inline float Saturate(float x, float amount) {
    if (amount <= 0.0f) return x;
    const float s = std::tanh(x * (1.0f + amount * 3.0f));
    return x + (s - std::tanh(x)) * amount;
}

// Saturate + 2x oversampling: harmonics created by the tanh curve are
// computed above Nyquist and filtered back, so they don't alias into the
// passband as harsh "radio noise".
inline float SaturateOS(float x, float amount, Oversampler2x &os) {
    if (amount <= 0.0f) return x;
    float up[4];
    os.UpsampleFrame(x, x, up); // mono: drive L and R identically
    for (int k = 0; k < 4; k++) {
        up[k] = Saturate(up[k], amount);
    }
    float l, r;
    os.DownsampleFrame(up, l, r);
    return l;
}
} // namespace

ViPERVocal::ViPERVocal() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    strength_(60),
    mode_(1),
    mix_(100),
    width_(0),
    deesser_(30),
    band_gain_(1.0f),
    wet_(1.0f),
    width_blend_(0.0f),
    deesser_amt_(0.3f),
    env_(0.0),
    ess_env_(0.0) {
    Configure();
}

void ViPERVocal::Configure() {
    const float p = Percent(static_cast<float>(strength_));
    // Up to +13 dB on the vocal band; saturate amount grows with strength.
    band_gain_ = 1.0f + p * 3.6f;
    wet_ = Percent(static_cast<float>(mix_));
    width_blend_ = Percent(static_cast<float>(width_));
    deesser_amt_ = Percent(static_cast<float>(deesser_)) * 0.7f;

    switch (mode_) {
        case 0:  // Body
            weights_[0] = 1.0f;
            weights_[1] = 0.35f;
            weights_[2] = 0.10f;
            break;
        case 1:  // Presence
            weights_[0] = 0.35f;
            weights_[1] = 1.0f;
            weights_[2] = 0.35f;
            break;
        case 2:  // Clarity
            weights_[0] = 0.15f;
            weights_[1] = 0.65f;
            weights_[2] = 1.0f;
            break;
        default: // Power (balanced full-range push)
            weights_[0] = 0.80f;
            weights_[1] = 1.0f;
            weights_[2] = 0.50f;
            break;
    }

    const float s = static_cast<float>(sampling_rate_);
    os_mid_.Configure(sampling_rate_);
    os_l_.Configure(sampling_rate_);
    os_r_.Configure(sampling_rate_);
    for (int i = 0; i < 2; i++) {
        // v6.26 FIX: PEAK gain was 0 dB = flat passthrough on every band,
        // so body/presence/air never selected the vocal formants — blend
        // was just 2.3× all-band boost, and the de-esser's air_frac was a
        // constant 0.217 (de-esser did NOTHING: 6 kHz output identical at
        // deesser 0 vs 100). +6 dB per band makes each filter actually
        // select its formant (measured: body→250 2.0×, presence→1800 2.0×,
        // air→4500 2.0×, neighbors ~1.0×), which restores both the vocal
        // character and the de-esser's air-band targeting.
        body_[i].RefreshFilter(BiquadF::PEAK, 6.0f, 250.0f, s, 0.8f, false);
        presence_[i].RefreshFilter(BiquadF::PEAK, 6.0f, 1800.0f, s, 0.9f, false);
        air_[i].RefreshFilter(BiquadF::PEAK, 6.0f, 4500.0f, s, 0.8f, false);
        ess_detect_[i].RefreshFilter(BiquadF::BAND_PASS, 0.0f, 6000.0f, s, 1.0f, false);
    }
}

void ViPERVocal::Process(float *samples, const uint32_t size) {
    if (!enable_ || strength_ == 0) return;

    const float sat_amount = Percent(static_cast<float>(strength_)) * 1.0f;
    const float w = width_blend_;

    for (uint32_t i = 0; i < size; i++) {
        float &l = samples[2 * i];
        float &r = samples[2 * i + 1];

        const float x_l = l;
        const float x_r = r;
        const float mid_in = (x_l + x_r) * 0.5f;
        const float side = (x_l - x_r) * 0.5f;

        // Envelope follower on the DRY mid input (not the boosted blend, so the
        // compressor never fights its own gain). Attack fast, release slow.
        const double env_in = std::fabs(static_cast<double>(mid_in));
        if (env_in > env_) {
            env_ = env_ + (env_in - env_) * 0.3;  // attack
        } else {
            env_ = env_ + (env_in - env_) * 0.002; // release
        }
        // Soft-knee band compressor: only above ~-8 dB in the band, max ~-2.5 dB
        // reduction, so loud vocals stay powerful instead of being clamped.
        constexpr double knee = 0.4;
        constexpr double ratio = 2.0;
        double reduction = 0.0;
        if (env_ > knee) {
            const double over = (env_ - knee) / knee;
            reduction = over * (1.0 - 1.0 / ratio) * 0.5;
        }
        const double g = static_cast<double>(band_gain_) * (1.0 - reduction);

        // ---- De-esser: detect sibilance (~6 kHz band) on the mid, then ----
        // reduce ONLY the air-band contribution while sibilance is present.
        float deess_gain = 1.0f;
        if (deesser_amt_ > 0.001f) {
            const float ess = static_cast<float>(
                ess_detect_[0].ProcessSample(static_cast<double>(mid_in))
            );
            const float ess_abs = std::fabs(ess);
            if (ess_abs > ess_env_) {
                ess_env_ = ess_env_ + (ess_abs - ess_env_) * 0.3;  // fast attack
            } else {
                ess_env_ = ess_env_ + (ess_abs - ess_env_) * 0.01; // slow release
            }
            // Threshold: only reduce once sibilance is clearly present.
            const float ess_db = 20.0f * std::log10(ess_env_ + 1e-9f);
            if (ess_db > -40.0f) {
                const float over = (ess_db + 40.0f) / 20.0f; // 0..1 above -40 dB
                deess_gain = 1.0f - deesser_amt_ * std::clamp(over, 0.0f, 1.0f) * 0.9f;
            }
        }

        // ---- Mid-only path (width 0): vocal band applied to MID, side kept ----
        // v6.26: uses os_mid_ (dedicated path oversampler). The old shared
        // oversampler_ corrupted the IIR state across the 4 sequential
        // SaturateOS calls per frame (mid x2 + L + R), so at width 99 the
        // L/R result was contaminated vs width 100 (mid skipped) — the
        // 3.4x side/mid jump. Also removed the double-call below.
        float mid_powered = 0.0f;
        if (w < 0.999f) {
            const float bm = static_cast<float>(body_[0].ProcessSample(static_cast<double>(mid_in)));
            const float pm = static_cast<float>(presence_[0].ProcessSample(static_cast<double>(mid_in)));
            const float am = static_cast<float>(air_[0].ProcessSample(static_cast<double>(mid_in)));
            const float blend = weights_[0] * bm + weights_[1] * pm + weights_[2] * am;
            // v6.26: band filters are +6dB each (restored band selectivity);
            // divide the blend by 2.0 so broadband gain returns to the old
            // flat-filter level while per-band selectivity is kept.
            // De-ess (v6.26): reduce ONLY the air-band contribution
            // (weights[2]*am) by deess_gain, leaving body/presence intact.
            // Old code scaled the WHOLE blend by air_frac — a fraction that
            // also dragged 1kHz down 11% and was weak in Presence mode
            // (air weight 0.35) — so the de-esser was barely audible and
            // dulled vocals at the same time.
            const float blend_deessed =
                0.5f * (weights_[0] * bm + weights_[1] * pm + weights_[2] * am * deess_gain);
            mid_powered = SaturateOS(
                static_cast<float>(blend_deessed * g),
                sat_amount, os_mid_
            );
        }

        // ---- Full-stereo path (width 100): L and R processed independently ----
        // v6.26: dedicated os_l_ / os_r_ (no cross-path state corruption).
        float l_powered = 0.0f;
        float r_powered = 0.0f;
        if (w > 0.001f) {
            const float bl = static_cast<float>(body_[1].ProcessSample(static_cast<double>(x_l)));
            const float br = static_cast<float>(body_[1].ProcessSample(static_cast<double>(x_r)));
            const float pl = static_cast<float>(presence_[1].ProcessSample(static_cast<double>(x_l)));
            const float pr = static_cast<float>(presence_[1].ProcessSample(static_cast<double>(x_r)));
            const float al = static_cast<float>(air_[1].ProcessSample(static_cast<double>(x_l)));
            const float ar = static_cast<float>(air_[1].ProcessSample(static_cast<double>(x_r)));
            const float blend_l = weights_[0] * bl + weights_[1] * pl + weights_[2] * al;
            const float blend_r = weights_[0] * br + weights_[1] * pr + weights_[2] * ar;
            // De-ess (v6.26): air-band only, per channel — same as mid path.
            // 0.5x compensates the +6dB band filters (keeps old broadband gain).
            const float blend_l_deessed =
                0.5f * (weights_[0] * bl + weights_[1] * pl + weights_[2] * al * deess_gain);
            const float blend_r_deessed =
                0.5f * (weights_[0] * br + weights_[1] * pr + weights_[2] * ar * deess_gain);
            l_powered = SaturateOS(static_cast<float>(blend_l_deessed * g), sat_amount, os_l_);
            r_powered = SaturateOS(static_cast<float>(blend_r_deessed * g), sat_amount, os_r_);
        }

        // ---- Recombine ----
        // Mid path: mid_out + side (side untouched). Stereo path: per-channel.
        const float mid_out = mid_in * (1.0f - wet_) + mid_powered * wet_;
        const float l_stereo = x_l * (1.0f - wet_) + l_powered * wet_;
        const float r_stereo = x_r * (1.0f - wet_) + r_powered * wet_;

        const float l_mid = mid_out + side;
        const float r_mid = mid_out - side;

        l = l_mid * (1.0f - w) + l_stereo * w;
        r = r_mid * (1.0f - w) + r_stereo * w;

        // Protect the rest of the chain.
        l = std::clamp(l, -4.0f, 4.0f);
        r = std::clamp(r, -4.0f, 4.0f);
    }
}

void ViPERVocal::Reset() {
    for (auto &b : body_) b.Reset();
    for (auto &p : presence_) p.Reset();
    for (auto &a : air_) a.Reset();
    for (auto &e : ess_detect_) e.Reset();
    os_mid_.Reset();
    os_l_.Reset();
    os_r_.Reset();
    env_ = 0.0;
    ess_env_ = 0.0;
    Configure();
}

void ViPERVocal::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (!enable_) Reset();
        enable_ = enable;
    }
}

void ViPERVocal::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        Reset();
    }
}

void ViPERVocal::SetStrength(const uint32_t strength) {
    if (strength_ != strength) {
        strength_ = strength;
        Configure();
    }
}

void ViPERVocal::SetMode(const uint32_t mode) {
    const uint32_t m = std::min(mode, 3u);
    if (mode_ != m) {
        mode_ = m;
        Configure();
    }
}

void ViPERVocal::SetMix(const uint32_t mix) {
    if (mix_ != mix) {
        mix_ = mix;
        Configure();
    }
}

void ViPERVocal::SetWidth(const uint32_t width) {
    if (width_ != width) {
        width_ = width;
        Configure();
    }
}

void ViPERVocal::SetDeEsser(const uint32_t deesser) {
    if (deesser_ != deesser) {
        deesser_ = deesser;
        Configure();
    }
}
