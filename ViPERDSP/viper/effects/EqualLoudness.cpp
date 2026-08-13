#include "EqualLoudness.h"
#include <cmath>
#include <cstdio>

// ISO 226:2003 table: frequencies 20..12500 Hz, 29 points.
static const float kFreqs[29] = {
    20.f, 25.f, 31.5f, 40.f, 50.f, 63.f, 80.f, 100.f, 125.f, 160.f,
    200.f, 250.f, 315.f, 400.f, 500.f, 630.f, 800.f, 1000.f, 1250.f,
    1600.f, 2000.f, 2500.f, 3150.f, 4000.f, 5000.f, 6300.f, 8000.f,
    10000.f, 12500.f};
static const float kAf[29] = {
    0.532f, 0.506f, 0.480f, 0.455f, 0.432f, 0.409f, 0.387f, 0.367f,
    0.349f, 0.330f, 0.315f, 0.301f, 0.288f, 0.276f, 0.267f, 0.259f,
    0.253f, 0.250f, 0.246f, 0.244f, 0.243f, 0.243f, 0.243f, 0.242f,
    0.242f, 0.245f, 0.254f, 0.271f, 0.301f};
static const float kLu[29] = {
    -31.6f, -27.2f, -23.0f, -19.1f, -15.9f, -13.0f, -10.3f, -8.1f,
    -6.2f, -4.5f, -3.1f, -2.0f, -1.1f, -0.4f, 0.0f, 0.3f, 0.5f,
    0.0f, -2.7f, -4.1f, -1.0f, 1.7f, 2.5f, 1.2f, -2.1f, -7.1f,
    -11.2f, -10.7f, -3.1f};
static const float kTf[29] = {
    78.5f, 68.7f, 59.5f, 51.1f, 44.0f, 37.5f, 31.5f, 26.5f, 22.1f,
    17.9f, 14.4f, 11.4f, 8.6f, 6.2f, 4.4f, 3.0f, 2.2f, 2.4f, 3.5f,
    1.7f, -1.3f, -4.2f, -6.0f, -5.4f, -1.5f, 6.0f, 12.6f, 13.9f, 12.3f};

EqualLoudness::EqualLoudness() {}

// ISO 226:2003 formula (section 4.1): Lp from loudness level Ln(phon).
float EqualLoudness::IsoLp(float phon, int idx) {
    const float af = kAf[idx];
    const float Lu = kLu[idx];
    const float Tf = kTf[idx];
    const float Ln = phon;
    // Af = 4.47e-3 * (10^(0.025*Ln) - 1.15) + (0.4 * 10^((Tf+Lu)/10 - 9))^af
    const float a1 = 4.47e-3f * (std::pow(10.f, 0.025f * Ln) - 1.15f);
    const float a2 = std::pow(0.4f * std::pow(10.f, (Tf + Lu) / 10.f - 9.f), af);
    const float Af = a1 + a2;
    // Lp = (10/af) * log10(Af) - Lu + 94
    return (10.f / af) * std::log10(Af) - Lu + 94.f;
}

void EqualLoudness::Reset() {
    for (auto &f : filt_l_) f.Reset();
    for (auto &f : filt_r_) f.Reset();
    dirty_ = true;
}

// Map app volume (0..100) to playback phon estimate: linear 40..90.
// (Header contract: 40..90. A 40..130 mapping would put vol=100 at
//  130 phon — above the hearing pain threshold — and break compensation.)
static float VolumeToPhon(int volume) {
    return 40.f + 50.f * (volume / 100.f);
}

// Build the 29-point compensation curve. Compensation is RELATIVE to 1 kHz
// (where the human ear is the reference), so the curve is 0 dB at 1 kHz by
// construction:
//   gain(f) = [Lp(phon_play, f) - phon_play] - [Lp(phon_ref, f) - phon_ref]
//           = Lp(phon_play, f) - Lp(phon_ref, f) + (phon_ref - phon_play)
// At low playback loudness the ear needs MORE level at bass/treble extremes,
// so this yields a positive bass shelf and a gentle treble lift, ~0 at mid.
void EqualLoudness::BuildTargetCurve(float *gains) {
    const float phon_play = VolumeToPhon(volume_);
    const float ref = (float)phon_ref_;
    const float offset = ref - phon_play;
    for (int i = 0; i < kTable; ++i) {
        float g = IsoLp(phon_play, i) - IsoLp(ref, i) + offset;
        // Clamp: compensation beyond +15 dB is speaker-crushing and outside
        // what the model supports cleanly; keep it musical.
        if (g > 15.f) g = 15.f;
        if (g < -12.f) g = -12.f;
        gains[i] = g;
    }
}

// Fit the 29-point target with 5 biquads: 2 shelves (low 120 Hz, high 9 kHz)
// and 3 peaks (320, 1.6k, 5k). We sample the target at those frequencies and
// configure each biquad directly (this keeps the fit simple, deterministic
// and cheap; exact least-squares fitting is overkill for a loudness curve).
void EqualLoudness::RefreshFilters() {
    if (!dirty_) return;
    dirty_ = false;

    float gains[29];
    BuildTargetCurve(gains);

    // Helper: linear interpolation of target at arbitrary freq (log freq).
    auto interp = [&](float f) {
        if (f <= kFreqs[0]) return gains[0];
        if (f >= kFreqs[kTable - 1]) return gains[kTable - 1];
        const float lf = std::log10(f);
        for (int i = 1; i < kTable; ++i) {
            if (kFreqs[i] >= f) {
                const float l0 = std::log10(kFreqs[i - 1]);
                const float l1 = std::log10(kFreqs[i]);
                const float t = (lf - l0) / (l1 - l0);
                return gains[i - 1] + t * (gains[i] - gains[i - 1]);
            }
        }
        return gains[kTable - 1];
    };

    const float strength = strength_ / 100.f;

    // Shelf frequencies and peak frequencies for the 5-band fit.
    const float f_low = 120.f, f_high = 9000.f;
    const float f_p1 = 320.f, f_p2 = 1600.f, f_p3 = 5000.f;

    const float g_low = interp(f_low) * strength;
    const float g_high = interp(f_high) * strength;
    const float g_p1 = interp(f_p1) * strength;
    const float g_p2 = interp(f_p2) * strength;
    const float g_p3 = interp(f_p3) * strength;

    const float sr = static_cast<float>(sampling_rate_);

    // BiquadF::RefreshFilter interprets gain_amp as dB for PEAK/SHELF types
    // (RBJ cookbook: A = 10^(dB/40), shelf/peak amplitude gain = A^2).
    filt_l_[0].RefreshFilter(BiquadF::LOW_SHELF, g_low, f_low, sampling_rate_, 0.707f, false);
    filt_l_[1].RefreshFilter(BiquadF::PEAK, g_p1, f_p1, sampling_rate_, 1.2f, false);
    filt_l_[2].RefreshFilter(BiquadF::PEAK, g_p2, f_p2, sampling_rate_, 1.0f, false);
    filt_l_[3].RefreshFilter(BiquadF::PEAK, g_p3, f_p3, sampling_rate_, 1.4f, false);
    filt_l_[4].RefreshFilter(BiquadF::HIGH_SHELF, g_high, f_high, sampling_rate_, 0.707f, false);

    // stereo: same coefficients
    for (int i = 0; i < 5; ++i) {
        filt_r_[i] = filt_l_[i];
    }
}

void EqualLoudness::Process(float *buf, uint32_t frames) {
    if (!enabled_) return;
    RefreshFilters();

    for (uint32_t i = 0; i < frames * 2; i += 2) {
        float l = buf[i];
        float r = buf[i + 1];
        for (int k = 0; k < 5; ++k) l = filt_l_[k].ProcessSample(l);
        for (int k = 0; k < 5; ++k) r = filt_r_[k].ProcessSample(r);
        buf[i] = l;
        buf[i + 1] = r;
    }
}
