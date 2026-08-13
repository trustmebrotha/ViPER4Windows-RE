#pragma once

#include "../utils/BiquadF.h"
#include "../utils/Oversampler2x.h"
#include <array>

// ViPER Vocal Power (reconstructed from scratch).
//
// An effect whose purpose is to make vocals cut through the mix. It is NOT a
// plain EQ: it builds a dedicated vocal-band signal (body ~250 Hz, presence
// ~1.8 kHz, air ~4.5 kHz) through three PEAK filters, applies gain staging and
// a bounded tanh saturation stage for "power", then mixes it back over the dry
// signal. A gentle envelope follower compresses the band so loud passages do
// not clip.
//
// Modes select the character curve:
//   0 = Body      (warmth, ~250 Hz dominant)
//   1 = Presence  (articulation, ~1.8 kHz dominant)
//   2 = Clarity   (air, ~4.5 kHz dominant)
//   3 = Power     (balanced full-range vocal push)
//
// Width (0..100) blends between pure mid/side (0 = vocal band applied to MID
// only, side untouched — the pro vocal technique) and full stereo (100 = L and
// R processed independently). Default 0 = mid-only for clean stereo image.
//
// De-esser (0..100) tames sibilance: a ~6 kHz band is detected and its gain is
// reduced only while sibilance is present (frequency-selective compression).
// This is the standard pro-vocal "de-ess" — applied to the MID channel so the
// stereo image is untouched.
//
// Strength: 0..100 overall intensity. Mix: 0..100 wet/dry of the vocal path.
// Everything is bounded (no recursive Harmonic util) so it cannot produce NaN.
// Filters use BiquadF (float + denormal flush) for ARMv7 efficiency.

class ViPERVocal {
public:
    ViPERVocal();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetSamplingRate(uint32_t sampling_rate);
    void SetStrength(uint32_t strength); // 0..100
    void SetMode(uint32_t mode);         // 0..3
    void SetMix(uint32_t mix);           // 0..100
    void SetWidth(uint32_t width);       // 0..100 (0 = mid/side, 100 = full stereo)
    void SetDeEsser(uint32_t deesser);   // 0..100 (sibilance reduction amount)

private:
    void Configure();

    bool enable_;
    uint32_t sampling_rate_;
    uint32_t strength_; // 0..100
    uint32_t mode_;     // 0..3
    uint32_t mix_;      // 0..100
    uint32_t width_;    // 0..100
    uint32_t deesser_;  // 0..100

    float band_gain_;   // from strength
    float wet_;         // from mix
    float width_blend_; // from width (0..1)
    float deesser_amt_; // from deesser (0..1)
    float weights_[3];  // body / presence / air weights for current mode

    std::array<BiquadF, 2> body_;      // PEAK ~250 Hz
    std::array<BiquadF, 2> presence_;  // PEAK ~1800 Hz
    std::array<BiquadF, 2> air_;       // PEAK ~4500 Hz
    std::array<BiquadF, 2> ess_detect_; // BAND_PASS ~6 kHz (sibilance detector)
    double env_;                       // envelope follower (mono mid)
    double ess_env_;                   // sibilance envelope

    // 2x oversampling for the tanh Saturate stage: saturation creates
    // harmonics above Nyquist; without oversampling they fold back as
    // aliasing (harsh "grit" on high notes).
    // v6.26: PER-PATH oversamplers. One shared oversampler_ was called
    // alternately by the mid path (2x!) and the L/R paths, corrupting the
    // IIR state across paths — at width 99 the L/R result differed from
    // width 100 (where the mid path is skipped) by 3.4x (side/mid 0.110
    // -> 0.413): the slider appeared dead below 100 then jumped.
    Oversampler2x os_mid_;   // mid-only path
    Oversampler2x os_l_;     // L channel (full-stereo path)
    Oversampler2x os_r_;     // R channel (full-stereo path)
};
