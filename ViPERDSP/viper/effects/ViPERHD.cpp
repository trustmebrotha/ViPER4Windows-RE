#include "ViPERHD.h"
#include "../constants.h"
#include <algorithm>
#include <cmath>

namespace {
float Percent(const float p) { return std::clamp(p, 0.0f, 100.0f) / 100.0f; }

// Asymmetric exciter waveshape (Aphex principle): one side compressed,
// the other expanded. Generates musically-related (even-ish) harmonics
// from the high-passed signal. k shapes the asymmetry; the exciter mix
// adds only a small amount back, so it stays musical.
inline float ExciterShape(const float x) {
    const float k = 1.8f;
    // Positive side expands (tanh above unity slope), negative side
    // compresses (gentler). Asymmetric -> generates even harmonics.
    return x > 0.0f ? std::tanh(x * k) * (1.0f / k) * 1.4f
                    : std::tanh(x * k) * (1.0f / k) * 0.6f;
}
} // namespace

ViPERHD::ViPERHD() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    strength_(0),
    air_gain_(0.0f),
    exciter_mix_(0.0f),
    transient_amt_(0.0f),
    fast_env_(0.0),
    slow_env_(0.0),
    gate_env_(0.0) {
    Configure();
}

void ViPERHD::Configure() {
    const float p = Percent(static_cast<float>(strength_));
    // Acceleration curve (user standard): 25% -> 68% of max, 50% -> 94%.
    // Makes the low end of the slider clearly audible (measured: linear
    // staging gave HD25 only +1.0dB on music).
    const float pe = 1.0f - std::pow(1.0f - p, 4.0f);
    // v6.46 AGGRESSIVE staging (user: "harus berasa di 25%"). Measured:
    // v6.34 gave only +0.2/+0.8/+2.8dB RMS at 25/50/100 on real music —
    // air @10.5k + exciter HP3k touched only thin treble. Fix: lower
    // bands (air 8k, exciter HP2k), raise gains. Target: 25% ~ +3dB,
    // 50% ~ +5dB, 100% ~ +8dB RMS.
    air_gain_ = pe * 10.0f;       // gated shelf, up to +10 dB
    exciter_mix_ = pe * 1.80f;    // aphex exciter wet, up to 1.80
    transient_amt_ = pe * 1.10f;  // transient expansion, up to 1.10
    const float s = static_cast<float>(sampling_rate_);
    oversampler_.Configure(sampling_rate_);
    for (int i = 0; i < 2; i++) {
        air_[i].RefreshFilter(
            BiquadF::HIGH_SHELF, air_gain_, 8000.0f, s, 0.707f, false
        );
        hp_exc_[i].RefreshFilter(
            BiquadF::HIGH_PASS, 0.0f, 2000.0f, s, 0.707f, false
        );
    }
}

void ViPERHD::Process(float *samples, const uint32_t size) {
    if (!enable_ || strength_ == 0) return;

    // Envelope time constants (per-sample coefficients).
    const float sr = static_cast<float>(sampling_rate_);
    const float atk_fast = 1.0f - std::exp(-1.0f / (0.001f * sr));  // 1 ms
    const float rel_fast = 1.0f - std::exp(-1.0f / (0.010f * sr));  // 10 ms
    const float atk_slow = 1.0f - std::exp(-1.0f / (0.030f * sr));  // 30 ms
    const float rel_slow = 1.0f - std::exp(-1.0f / (0.120f * sr));  // 120 ms
    const float gate_atk = 1.0f - std::exp(-1.0f / (0.002f * sr));  // 2 ms
    const float gate_rel = 1.0f - std::exp(-1.0f / (0.200f * sr));  // 200 ms

    float up[4];
    for (uint32_t i = 0; i < size; i++) {
        float l = samples[2 * i];
        float r = samples[2 * i + 1];

        // --- Harmonic exciter (Aphex-style): HP 3 kHz -> asymmetric shape
        // at 2x -> small wet mix back. Musically-related "air".
        const float el = static_cast<float>(hp_exc_[0].ProcessSample(static_cast<double>(l)));
        const float er = static_cast<float>(hp_exc_[1].ProcessSample(static_cast<double>(r)));
        oversampler_.UpsampleFrame(el, er, up);
        for (int k = 0; k < 4; k++) up[k] = ExciterShape(up[k]);
        float sl, sr;
        oversampler_.DownsampleFrame(up, sl, sr);
        // DC blocker on the exciter path: ExciterShape is asymmetric
        // (1.4x expand / 0.6x compress) and its average is non-zero —
        // measured +0.089 DC (-21dBFS) at mix 1.8, which would bias the
        // master limiter and stress woofers. Remove it here.
        const float dcl = sl - exc_dc_x1_l_ + 0.999f * exc_dc_y1_l_;
        const float dcr = sr - exc_dc_x1_r_ + 0.999f * exc_dc_y1_r_;
        exc_dc_x1_l_ = sl; exc_dc_x1_r_ = sr;
        exc_dc_y1_l_ = dcl; exc_dc_y1_r_ = dcr;
        sl = dcl; sr = dcr;

        // Noise gate: high-band envelope gates both the exciter and the air
        // shelf, so quiet passages don't get hiss.
        const float hi = 0.5f * (std::fabs(el) + std::fabs(er));
        const float gate_coef = hi > gate_env_ ? gate_atk : gate_rel;
        gate_env_ += gate_coef * (static_cast<double>(hi) - gate_env_);
        // v6.46f: gate threshold 0.02 (-34dBFS) menutup penuh pada musik treble
        // tenang -> HD terdengar mati. 0.005 = -46dBFS: musik normal buka penuh,
        // keheningan tetap ter-gate (anti-hiss).
        const float gate = std::clamp(static_cast<float>(gate_env_) / 0.005f, 0.0f, 1.0f);

        l += sl * exciter_mix_ * gate;
        r += sr * exciter_mix_ * gate;

        // --- Air shelf (noise-gated): blend in only the shelf's *addition*,
        // scaled by the gate, so silence stays flat.
        const float al = static_cast<float>(air_[0].ProcessSample(static_cast<double>(l)));
        const float ar = static_cast<float>(air_[1].ProcessSample(static_cast<double>(r)));
        l += (al - l) * gate;
        r += (ar - r) * gate;

        // --- Transient expansion: parallel fast/slow envelopes. The
        // difference is positive only during real attacks; boost just those.
        const float mid = 0.5f * (l + r);
        const float a = std::fabs(mid);
        fast_env_ += (a > fast_env_ ? atk_fast : rel_fast) * (static_cast<double>(a) - fast_env_);
        slow_env_ += (a > slow_env_ ? atk_slow : rel_slow) * (static_cast<double>(a) - slow_env_);
        const float trans = std::max(0.0f, static_cast<float>(fast_env_ - slow_env_));
        const float gain = 1.0f + transient_amt_ * std::clamp(trans / 0.05f, 0.0f, 1.0f);
        l *= gain;
        r *= gain;

        // --- Internal soft ceiling ---
        // The master limiter lives at -0.5 dBFS (0.9441) with a 80 ms
        // release; when a loud effect pushed peaks past it, the limiter
        // ducked the ENTIRE mix for the release window — which made the
        // strength slider appear to do nothing (or get quieter) on loud
        // material. Clamp softly at 0.85 so we never trip the master
        // limiter: linear below the ceiling, gentle tanh fold above.
        // Only extreme peaks are touched; normal material passes through.
        constexpr float kHdCeil = 0.85f;
        const float soft_l = (std::fabs(l) <= kHdCeil)
                                 ? l
                                 : std::copysign(
                                       kHdCeil + (kHdCeil * 0.15f) *
                                           std::tanh((std::fabs(l) - kHdCeil) / (kHdCeil * 0.15f)),
                                       l);
        const float soft_r = (std::fabs(r) <= kHdCeil)
                                 ? r
                                 : std::copysign(
                                       kHdCeil + (kHdCeil * 0.15f) *
                                           std::tanh((std::fabs(r) - kHdCeil) / (kHdCeil * 0.15f)),
                                       r);
        samples[2 * i] = soft_l;
        samples[2 * i + 1] = soft_r;
    }
}

void ViPERHD::Reset() {
    for (auto &a : air_) a.Reset();
    for (auto &h : hp_exc_) h.Reset();
    oversampler_.Reset();
    fast_env_ = slow_env_ = gate_env_ = 0.0;
    exc_dc_x1_l_ = exc_dc_x1_r_ = exc_dc_y1_l_ = exc_dc_y1_r_ = 0.0f;
    Configure();
}

void ViPERHD::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (!enable_) Reset();
        enable_ = enable;
    }
}

void ViPERHD::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        Reset();
    }
}

void ViPERHD::SetStrength(const uint32_t strength) {
    if (strength_ != strength) {
        strength_ = strength;
        Configure();
    }
}
