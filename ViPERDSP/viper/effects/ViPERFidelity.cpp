#include "ViPERFidelity.h"
#include "../constants.h"
#include <algorithm>
#include <cmath>

namespace {
float Percent(const float p) { return std::clamp(p, 0.0f, 100.0f) / 100.0f; }

// Bounded odd-harmonic exciter: a stateless soft saturator driven lightly.
// Returns a value in roughly [-1, 1]; combined with a small gain it adds
// presence without diverging (unlike the recursive Harmonic util).
inline float Excite(float x, float amount) {
    if (amount <= 0.0f) return 0.0f;
    const float xa = std::tanh(x * (1.0f + amount * 4.0f));
    const float xb = std::tanh(x);
    return (xa - xb) * amount;
}

} // namespace

ViPERFidelity::ViPERFidelity() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    strength_(0),
    mode_(50),
    harmonic_gain_(0.0f),
    air_gain_(0.0f),
    air_env_(0.0) {
    Configure();
}

void ViPERFidelity::Configure() {
    const float p = Percent(static_cast<float>(strength_));
    // v6.36: mode AKTIF (sebelumnya no-op). Mode menggeser keseimbangan
    // air <-> harmonic:
    //   mode 0   -> emphasis AIR (presence/terang): shelf +6dB, harmonic 0.20
    //   mode 50  -> seimbang: shelf +4.5dB, harmonic ~0.53
    //   mode 100 -> emphasis HARMONIC (punch/tegas): shelf +3dB, harmonic 0.85
    const float mp = Percent(static_cast<float>(mode_));
    harmonic_gain_ = p * (0.20f + 0.65f * mp);          // 0.20..0.85 (was 0.25 flat)
    air_gain_ = p * (3.0f + 3.0f * (1.0f - mp));        // 6.0..3.0 dB shelf (was 3.0 flat)

    const float s = static_cast<float>(sampling_rate_);
    for (int i = 0; i < 2; i++) {
        air_[i].RefreshFilter(
            BiquadF::HIGH_SHELF, air_gain_, 6000.0f, s, 0.707f, false
        );
    }
}

void ViPERFidelity::Process(float *samples, const uint32_t size) {
    if (!enable_ || strength_ == 0) return;

    for (uint32_t i = 0; i < size; i++) {
        float &l = samples[2 * i];
        float &r = samples[2 * i + 1];

        // --- Dynamic air: envelope-gated high-shelf. The shelf gain is only
        // reduced when the signal is near-silence, so quiet passages don't get
        // a hiss boost, while normal program material keeps the full air lift
        // (pro "noise-gated EQ" behaviour). Gate = min(1, env/thr).
        const float mid = (l + r) * 0.5f;
        const double env_in = std::fabs(static_cast<double>(mid));
        if (env_in > air_env_) {
            air_env_ = air_env_ + (env_in - air_env_) * 0.3;  // attack
        } else {
            air_env_ = air_env_ + (env_in - air_env_) * 0.002; // release
        }
        const double gate = std::min(1.0, air_env_ / 0.03);

        // --- Harmonic / presence restoration (bounded, stateless) ---
        // Air shelf added as the DIFFERENCE (la - l), so the dry signal is
        // never replaced or scaled by the gate. The gate only ducks the
        // added HF lift near silence (noise-gated EQ), exactly like
        // ViPERHD. The old `l = la * gate` scaled the WHOLE signal by the
        // gate — at low volume (env < 0.03) the gate dropped to <1 and
        // pressed the entire signal down (measured gain 0.49 @ amp 0.01).
        const float la = static_cast<float>(air_[0].ProcessSample(static_cast<double>(l)));
        const float ra = static_cast<float>(air_[1].ProcessSample(static_cast<double>(r)));
        l += (la - l) * static_cast<float>(gate) + Excite(l, harmonic_gain_);
        r += (ra - r) * static_cast<float>(gate) + Excite(r, harmonic_gain_);

        // Hard clamp to protect the rest of the chain from runaway.
        l = std::clamp(l, -4.0f, 4.0f);
        r = std::clamp(r, -4.0f, 4.0f);
    }
}

void ViPERFidelity::Reset() {
    for (auto &a : air_) a.Reset();
    air_env_ = 0.0;
    Configure();
}

void ViPERFidelity::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (!enable_) Reset();
        enable_ = enable;
    }
}

void ViPERFidelity::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        Reset();
    }
}

void ViPERFidelity::SetStrength(const uint32_t strength) {
    if (strength_ != strength) {
        strength_ = strength;
        Configure();
    }
}

void ViPERFidelity::SetMode(const uint32_t mode) {
    if (mode_ != mode) {
        mode_ = mode;
        Configure();
    }
}
