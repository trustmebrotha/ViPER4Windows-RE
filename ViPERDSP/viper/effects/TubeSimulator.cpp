#include "TubeSimulator.h"
#include "../constants.h"
#include <algorithm>
#include <cmath>

namespace {

float P(const float p) { return std::clamp(p, 0.0f, 100.0f) / 100.0f; }

// ---- Koren triode model, 12AX7 (Norman Koren 1996) ----
// E1 = (Vp/Kp) * ln(1 + exp(Kp * (1/mu + (Vg+Vct)/sqrt(Kvb+Vp^2))))
// Ia = E1^Ex / Kg1                         [A]
constexpr float kMu  = 100.26f;
constexpr float kEx  = 1.394f;
constexpr float kKg1 = 1651.8f;
constexpr float kKp  = 1000.0f;
constexpr float kKvb = 524.0f;
constexpr float kVct = 0.5f;

// Common-cathode stage
constexpr float kBPlus = 300.0f;   // B+ supply
constexpr float kRp    = 100000.0f;// plate resistor
constexpr float kVbias = -2.0f;    // grid bias
constexpr float kVpMin = 8.0f;     // plate saturation floor (avoid negative Vp)

// Grid-conduction softplus scale (Dempwolf-style grid current stealing)
constexpr float kGridScale = 0.18f;

float KorenE1(const float Vg, const float Vp) {
    const float denom = std::sqrt(kKvb + Vp * Vp);
    const float arg = kKp * (1.0f / kMu + (Vg + kVct) / denom);
    const float e1 = (Vp / kKp) * std::log1p(std::exp(std::min(arg, 60.0f)));
    return e1;
}

// Plate current (A), monotone in Vp -> fixed-point iteration converges.
float KorenIa(const float Vg, const float Vp) {
    const float e1 = KorenE1(Vg, Vp);
    const float ia = std::pow(std::max(e1, 0.0f), kEx) / kKg1;
    return ia;
}

// Solve the plate voltage for a given grid voltage with 3 fixed-point
// passes. Returns the PLATE VOLTAGE (inverted stage: grid up -> plate down).
float SolvePlate(const float Vg) {
    float Vp = kBPlus;
    for (int i = 0; i < 3; i++) {
        const float ia = KorenIa(Vg, Vp);
        Vp = kBPlus - ia * kRp;
        if (Vp < kVpMin) Vp = kVpMin;
    }
    return Vp;
}

// Grid conduction: when the grid swings positive, grid current steals
// plate current. Softplus = smooth onset (no discontinuity).
float GridConduct(const float Vg) {
    if (Vg <= 0.0f) return 0.0f;
    return kGridScale * std::log1p(std::exp(2.0f * Vg));
}

// Full stage: grid voltage (bias + audio) -> normalized plate swing.
// Returns value roughly in [-1, 1] for heavy drive, linear small-signal.
float TubeStage(const float x, const float pre_gain, const float vp_idle,
                const float out_scale) {
    const float Vg = kVbias + x * pre_gain;
    float Vp = SolvePlate(Vg);
    // Grid conduction steals plate current on hot positive peaks:
    // reduce plate swing proportionally to grid current.
    const float g = GridConduct(Vg);
    Vp += g * (Vp - kVpMin); // grid current pulls plate down further
    if (Vp < kVpMin) Vp = kVpMin;
    // Plate swing is INVERTED (grid up -> plate down, common cathode).
    // Return the NEGATED swing so the wet signal is in-phase with the dry
    // input; otherwise wet/dry mix cancels (sounds "pressed/held back").
    return (vp_idle - Vp) * out_scale;
}

} // namespace

TubeSimulator::TubeSimulator() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    drive_(40),
    mix_(60),
    pre_gain_(1.0f),
    wet_(0.6f),
    dry_(0.4f),
    vp_idle_(0.0f),
    out_scale_(1.0f) {
    Configure();
}

void TubeSimulator::Configure() {
    const float p = P(static_cast<float>(drive_));
    // Drive 0..100 -> pre-gain 0.5 .. 5.5 (gentle warmth .. heavy saturation).
    // Widened from 0.5..4.0 so the drive slider has a clearly audible
    // range even through a low mix (reported: "Drive does nothing").
    // Capped at 5.5: beyond that the Koren stage goes odd-harmonic
    // dominant (H3 > H2) — no longer tube-like.
    pre_gain_ = 0.5f + p * 5.0f;
    // Mix stays the user's dry/wet balance, BUT heavy drive forces a
    // minimum wet presence so the tube character is audible even at low
    // mix values (e.g. mix 7% + drive 100 => at least 20% wet).
    wet_ = P(static_cast<float>(mix_));
    wet_ = std::max(wet_, p * 0.20f);
    dry_ = 1.0f - wet_;

    // Idle operating point + small-signal normalization.
    vp_idle_ = SolvePlate(kVbias);
    // Small-signal slope around idle: dVp/dVg. Sample numerically.
    const float h = 0.05f;
    const float vp_hi = SolvePlate(kVbias - h);
    const float vp_lo = SolvePlate(kVbias + h);
    const float slope = (vp_lo - vp_hi) / (2.0f * h); // negative (inverted)
    // Normalize so small-signal output ~= input (unity gain at low drive).
    out_scale_ = 1.0f / std::max(-slope, 1e-6f);

    // Dynamic sag depth scales with drive (heavier current draw).
    // Relative to idle plate current: full drive -> ~2-3 dB relaxation.
    sag_env_ = 0.0f;
    ia_idle_ = KorenIa(kVbias, vp_idle_);
    sag_scale_ = 0.005f + p * 0.025f;

    oversampler_.Configure(sampling_rate_);
    const float s = static_cast<float>(sampling_rate_);
    for (int i = 0; i < 2; i++) {
        coupling_hp_[i].RefreshFilter(
            BiquadF::HIGH_PASS, 0.0f, 40.0f, s, 0.707f, false
        );
        ot_lp_[i].RefreshFilter(
            BiquadF::LOW_PASS, 0.0f, 15000.0f, s, 0.5f, false
        );
        presence_[i].RefreshFilter(
            BiquadF::PEAK, 2.5f, 3500.0f, s, 0.9f, false
        );
    }
}

void TubeSimulator::Process(float *samples, const uint32_t size) {
    if (!enable_) return;

    const float attack = 1.0f - std::exp(-1.0f / (0.005f * static_cast<float>(sampling_rate_)));
    const float release = 1.0f - std::exp(-1.0f / (0.300f * static_cast<float>(sampling_rate_)));

    float up[4];
    for (uint32_t i = 0; i < size; i++) {
        const float in_l = samples[2 * i];
        const float in_r = samples[2 * i + 1];
        const float in = 0.5f * (in_l + in_r);

        // Dynamic supply sag: envelope of plate-current drive relative to
        // idle. While hot, supply droops and gain relaxes; slow recovery
        // gives the classic tube "pump" on bass transients.
        const float Vg_drive = kVbias + in * pre_gain_;
        const float ia_drive = KorenIa(Vg_drive, vp_idle_);
        const float sag_target = (ia_drive - ia_idle_) / std::max(ia_idle_, 1e-9f);
        sag_env_ += (sag_target > sag_env_ ? attack : release) * (sag_target - sag_env_);
        const float sag_gain = 1.0f / (1.0f + sag_scale_ * sag_env_);

        // 2x oversample, shape at 2x, anti-alias decimate.
        oversampler_.UpsampleFrame(in_l, in_r, up);
        for (int k = 0; k < 4; k++) {
            up[k] = TubeStage(up[k], pre_gain_, vp_idle_, out_scale_) * sag_gain;
        }
        float shaped_l, shaped_r;
        oversampler_.DownsampleFrame(up, shaped_l, shaped_r);

        // Coupling-capacitor high-pass: removes DC tilt / bias.
        const float hp_l = coupling_hp_[0].ProcessSample(shaped_l);
        const float hp_r = coupling_hp_[1].ProcessSample(shaped_r);

        // Output transformer: LF handled, roll off HF, presence character.
        const float ot_l = ot_lp_[0].ProcessSample(hp_l);
        const float ot_r = ot_lp_[1].ProcessSample(hp_r);
        const float out_l = presence_[0].ProcessSample(ot_l);
        const float out_r = presence_[1].ProcessSample(ot_r);

        // Wet/dry blend, protect the chain.
        samples[2 * i] = std::clamp(in_l * dry_ + out_l * wet_, -4.0f, 4.0f);
        samples[2 * i + 1] = std::clamp(in_r * dry_ + out_r * wet_, -4.0f, 4.0f);
    }
}

void TubeSimulator::Reset() {
    for (auto &h : coupling_hp_) h.Reset();
    for (auto &h : ot_lp_) h.Reset();
    for (auto &h : presence_) h.Reset();
    oversampler_.Reset();
    Configure();
}

void TubeSimulator::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (enable) Reset();
        enable_ = enable;
    }
}

void TubeSimulator::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        Configure();
    }
}

void TubeSimulator::SetDrive(const uint32_t drive) {
    if (drive_ != drive) {
        drive_ = drive;
        Configure();
    }
}

void TubeSimulator::SetMix(const uint32_t mix) {
    if (mix_ != mix) {
        mix_ = mix;
        Configure();
    }
}
