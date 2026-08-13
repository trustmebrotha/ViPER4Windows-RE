#pragma once

#include "BiquadF.h"
#include <array>

// 2x oversampling helper for nonlinear (waveshaper) effects.
//
// Distortion creates harmonics above Nyquist; without oversampling they fold
// back as aliasing. This helper does proper 2x oversampling:
//   upsample = zero-stuff + 8th-order Butterworth LP (4 cascaded biquads),
//              with +6 dB gain compensation (zero-stuff halves amplitude),
//   downsample = 8th-order anti-alias LP + decimate (take every 2nd sample).
//
// Cutoff is ~0.25*fs2 = original Nyquist (fs/2), so the passband stays flat
// to ~18 kHz while the zero-stuff image (starts at fs2/2) is suppressed
// with ~48 dB/oct (8th order) — audiophile-grade anti-aliasing. A harmonic
// at 30 kHz (2nd of a 15 kHz tone) gets ~15 dB more rejection than the old
// 4th-order filter, cutting the fold-back at 18 kHz to well under 1%.
//
// Usage per stereo frame:
//   float up[4];
//   os.UpsampleFrame(l, r, up);      // [L0,R0,L1,R1] at 2x
//   for (k=0;k<4;k++) up[k] = curve(up[k]);
//   float ol, or; os.DownsampleFrame(up, ol, or);
class Oversampler2x {
public:
    Oversampler2x();

    void Configure(uint32_t sampling_rate);
    void Reset();

    // `out` must hold 4 floats (2x stereo: L0,R0,L1,R1).
    void UpsampleFrame(float in_l, float in_r, float *out);

    // `in` holds 4 floats; produces one 1x stereo frame.
    void DownsampleFrame(const float *in, float &out_l, float &out_r);

private:
    // 4 cascaded Butterworth stages per channel, per direction (8th order).
    std::array<BiquadF, 8> up_lp_;   // L: 4, R: 4
    std::array<BiquadF, 8> dn_lp_;   // L: 4, R: 4
};
