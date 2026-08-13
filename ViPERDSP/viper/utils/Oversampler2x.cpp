#include "Oversampler2x.h"
#include <algorithm>
#include <cmath>

// The zero-stuff image starts at fs2/2 = original Nyquist. An 8th-order
// Butterworth LP at 0.25 * fs2 (= fs/2, the original Nyquist) keeps the
// passband flat to ~18 kHz and gives ~48 dB/oct suppression of the image
// above Nyquist, so the image cannot fold back on decimation.
static constexpr float kCutoffRatio = 0.25f;

Oversampler2x::Oversampler2x() {
    Configure(44100);
}

void Oversampler2x::Configure(const uint32_t sampling_rate) {
    const float fs2 = 2.0f * static_cast<float>(sampling_rate);
    const uint32_t sr2 = static_cast<uint32_t>(fs2);
    const float cutoff = kCutoffRatio * fs2;
    // 8th-order Butterworth = 4 cascaded 2nd-order stages (standard
    // Butterworth pole-pair decomposition).
    const float qs[4] = {0.5098f, 0.6013f, 0.8997f, 2.5629f};
    for (int ch = 0; ch < 2; ch++) {
        for (int stage = 0; stage < 4; stage++) {
            const int idx = ch * 4 + stage;
            up_lp_[idx].RefreshFilter(BiquadF::LOW_PASS, 0.0f, cutoff, sr2, qs[stage], false);
            dn_lp_[idx].RefreshFilter(BiquadF::LOW_PASS, 0.0f, cutoff, sr2, qs[stage], false);
        }
    }
}

void Oversampler2x::Reset() {
    for (auto &f : up_lp_) f.Reset();
    for (auto &f : dn_lp_) f.Reset();
}

void Oversampler2x::UpsampleFrame(const float in_l, const float in_r, float *out) {
    // Zero-stuff: L0 = x, L1 = 0 (same for R). Then LP interpolates; the
    // zero-stuff halves amplitude, so compensate with +6 dB (x2).
    float l0 = in_l;
    float l1 = 0.0f;
    for (int stage = 0; stage < 4; stage++) {
        l0 = up_lp_[0 * 4 + stage].ProcessSample(l0);
        l1 = up_lp_[0 * 4 + stage].ProcessSample(l1);
    }
    float r0 = in_r;
    float r1 = 0.0f;
    for (int stage = 0; stage < 4; stage++) {
        r0 = up_lp_[1 * 4 + stage].ProcessSample(r0);
        r1 = up_lp_[1 * 4 + stage].ProcessSample(r1);
    }
    out[0] = l0 * 2.0f;
    out[1] = r0 * 2.0f;
    out[2] = l1 * 2.0f;
    out[3] = r1 * 2.0f;
}

void Oversampler2x::DownsampleFrame(const float *in, float &out_l, float &out_r) {
    // Anti-alias both 2x samples, then keep the even (original-rate) sample.
    float l0 = in[0];
    float l1 = in[2];
    for (int stage = 0; stage < 4; stage++) {
        l0 = dn_lp_[0 * 4 + stage].ProcessSample(l0);
        l1 = dn_lp_[0 * 4 + stage].ProcessSample(l1);
    }
    float r0 = in[1];
    float r1 = in[3];
    for (int stage = 0; stage < 4; stage++) {
        r0 = dn_lp_[1 * 4 + stage].ProcessSample(r0);
        r1 = dn_lp_[1 * 4 + stage].ProcessSample(r1);
    }
    out_l = l0; // decimate even
    out_r = r0;
}
