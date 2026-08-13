#pragma once

#include "../utils/BiquadF.h"
#include "../utils/Oversampler2x.h"
#include <array>
#include <cmath>

// ViPER Distortion (modelled from scratch, engine v3).
//
// A guitar-amp style waveshaper with three transfer curves and a post tone
// control, blended with the dry signal so it can be used subtly. Unlike the
// Tube Simulator (which is a gentle smoothing filter) this is an intentional
// non-linearity.
//
// v3: waveshaping now runs at 2x oversampling (zero-stuff + interpolation +
// anti-alias decimation) so harmonics above Nyquist don't fold back as
// aliasing. The tone filter still runs at base rate.
//
// v4: professional pre/de-emphasis (amp voicing): a 120 Hz high-pass before
// the shaper removes bass mud that would otherwise over-drive the curve, and
// a gentle 8 kHz low-pass after the shaper tames harsh upper harmonics — the
// classic guitar-amp "pre-emphasis" trick.
//
//   - type: 0 = soft (tanh), 1 = hard (foldback), 2 = symmetric (cubic)
//   - drive: 0..100  -> pre-gain into the shaper
//   - tone: 0..100   -> low-pass cutoff (0 = dark, 100 = bright)
//   - mix: 0..100    -> wet/dry blend

class ViPERDistortion {
public:
    ViPERDistortion();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetSamplingRate(uint32_t sampling_rate);
    void SetType(uint32_t type);
    void SetDrive(uint32_t drive); // 0..100
    void SetTone(uint32_t tone);   // 0..100
    void SetMix(uint32_t mix);      // 0..100

private:
    void Configure();

    static double Shape(double x, uint32_t type);

    bool enable_;
    uint32_t sampling_rate_;
    uint32_t type_;
    uint32_t drive_; // 0..100
    uint32_t tone_;  // 0..100
    uint32_t mix_;   // 0..100

    float pre_gain_;
    float wet_;
    float dry_;

    Oversampler2x oversampler_;
    std::array<BiquadF, 2> tone_filter_;
    std::array<BiquadF, 2> pre_hp_;   // 120 Hz HP (pre-emphasis)
    std::array<BiquadF, 2> post_lp_;  // 8 kHz LP (de-emphasis)
};
