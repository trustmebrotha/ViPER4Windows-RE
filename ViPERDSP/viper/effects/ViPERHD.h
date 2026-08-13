#pragma once

#include "../utils/BiquadF.h"
#include "../utils/Oversampler2x.h"
#include <array>

// ViPER HD (reconstructed, engine v6.9).
//
// "ViPER HD" in original V4A is a marketing term for a resolution/clarity
// enhancer aimed at recovering detail lost in lossy (MP3/AAC) compression.
//
// v6.9 upgrade (per research: Aphex Aural Exciter SOS 1993 interview with
// Marvin Caesar; transient-designer theory — fast/slow parallel envelope
// followers; noise-gating practice):
//
//   1. HARMONIC EXCITER (Aphex-style): the original exciter generates
//      harmonics by high-passing the signal then applying an ASYMMETRIC
//      waveshape (one side compressed, the other expanded) and mixing a
//      small amount back. This creates "air" that is musically related to
//      the source (harmonics of what is already there) instead of a static
//      shelf. The exciter is 2x oversampled to avoid aliasing.
//
//   2. TRANSIENT EXPANSION: the old differentiator (l - prev) is a first
//      order high-pass that also amplifies HF noise. A proper transient
//      designer runs two envelope followers in parallel (fast ~1ms and
//      slow ~30ms) and expands the DIFFERENCE, so only real attacks get a
//      gain boost while sustain/silence stays untouched and noise stays flat.
//
//   3. NOISE-GATED AIR: the air shelf (high-shelf ~10.5 kHz) is gated by a
//      high-band envelope follower — when there is little high-frequency
//      content (quiet passages), the shelf contribution fades, so the
//      enhancer does not add hiss to silence.
//
// Strength: 0..100 percent (drives all three mechanisms proportionally).
class ViPERHD {
public:
    ViPERHD();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetSamplingRate(uint32_t sampling_rate);
    void SetStrength(uint32_t strength); // 0..100

private:
    void Configure();

    bool enable_;
    uint32_t sampling_rate_;
    uint32_t strength_; // 0..100

    float air_gain_;      // shelf gain (dB), gated
    float exciter_mix_;   // aphex harmonic exciter wet amount
    float transient_amt_; // transient expansion amount

    double fast_env_;   // fast envelope follower (attack detection)
    double slow_env_;   // slow envelope follower (sustain reference)
    double gate_env_;   // high-band envelope for air gate

    // Exciter DC blocker state (asymmetric shape -> DC offset)
    float exc_dc_x1_l_ = 0.0f;
    float exc_dc_x1_r_ = 0.0f;
    float exc_dc_y1_l_ = 0.0f;
    float exc_dc_y1_r_ = 0.0f;

    Oversampler2x oversampler_;          // 2x for the exciter waveshaper
    std::array<BiquadF, 2> air_;         // HIGH_SHELF ~10.5 kHz
    std::array<BiquadF, 2> hp_exc_;      // HIGH_PASS ~3 kHz (exciter front)
};
