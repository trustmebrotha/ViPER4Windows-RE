#pragma once

#include "../utils/BiquadF.h"
#include "../utils/Oversampler2x.h"
#include <array>

// ViPER Tube Simulator — audiophile rebuild (engine v6.20).
//
// v6.9 replaces the grey-box "pow(v,1.5)+atan" curve with the physical
// Koren triode model (Norman Koren 1996, 12AX7 parameters from
// amperatubes/effectrode SPICE sets):
//
//     E1 = (Vp/Kp) * ln(1 + exp(Kp * (1/mu + (Vg+Vct)/sqrt(Kvb+Vp^2))))
//     Ia = E1^Ex / Kg1                      [A]
//
//     mu=100.26  Ex=1.394  Kg1=1651.8  Kp=1000  Kvb=524  Vct=0.5
//
// Why Koren (research: Koren SPICE paper, Dempwolf WDF triode models,
// CCRMA/FAUST grey-box vs circuit models, Zölzer physically-motivated
// triode):
//   1. SMOOTH transfer (log-exp) — no derivative discontinuity at cutoff,
//      so the harmonic ladder is even-dominant and alias-free like a real
//      triode, instead of the hard-clip-like spectrum (H2~H3~H4~H5) that a
//      naive power-law + atan produced (measured in prototype).
//   2. PHYSICAL PLATE SAG: plate voltage is solved interactively
//        Vp = B+ - Ia * Rp      (B+ = 300 V, Rp = 100 kOhm)
//      so hot signal draws current, pulls the plate down, and the stage
//      gain relaxes — real power-supply sag, not an envelope-follower hack.
//   3. GRID CONDUCTION added (Koren ignores Vg>0): a softplus grid-current
//      term steals plate current on hot positive peaks (Dempwolf-style),
//      the classic blocking-distortion transient control.
//
// Fixed-point iteration (3 passes) converges since Ia is monotone in Vp.
// Cost: ~3 exp/log per sample per channel at 2x oversample — fine on
// ARMv8-A and acceptable on ARMv7 for a single effect.
//
// Output is the plate swing (inverted stage), normalized to ~unity
// small-signal, DC-blocked (coupling cap), then the output-transformer
// LP + presence stage (unchanged from v6.8).
class TubeSimulator {
public:
    TubeSimulator();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetSamplingRate(uint32_t sampling_rate);
    void SetDrive(uint32_t drive); // 0..100
    void SetMix(uint32_t mix);     // 0..100

private:
    void Configure();

    bool enable_;
    uint32_t sampling_rate_;
    uint32_t drive_; // 0..100
    uint32_t mix_;   // 0..100

    float pre_gain_;
    float wet_;
    float dry_;
    float vp_idle_;   // idle plate voltage (for normalization)
    float out_scale_; // small-signal normalization

    // Dynamic supply sag: smoothed plate current -> gain relaxation.
    // Fast attack (~5 ms) / slow recovery (~300 ms) emulates the B+
    // supply capacitor drooping under heavy current draw.
    float sag_env_ = 0.0f;
    float sag_scale_ = 0.0f;
    float ia_idle_ = 0.0f;    // idle plate current (relative sag reference)

    Oversampler2x oversampler_;
    std::array<BiquadF, 2> coupling_hp_; // 40 Hz HP (coupling capacitor emu)
    std::array<BiquadF, 2> ot_lp_;       // ~15 kHz LP (output transformer)
    std::array<BiquadF, 2> presence_;    // ~3.5 kHz presence peak
};
