#pragma once

#include "../utils/BiquadF.h"
#include <array>
#include <cstdint>

// Spatial Audio — first-order Ambisonics binaural decoder (engine v6.19).
//
// Replaces the old 4-speaker Haas-style Headphone Surround, which sounded
// "wide but not surround". Real 3D spatial audio over headphones uses
// Ambisonics: the stereo signal is ENCODED into B-format (W,X,Y,Z) and
// DECODED to 8 virtual loudspeakers placed around a sphere (FL,FR,BL,BR
// horizontal + FU,BU,LU,RU elevated). Each virtual speaker is rendered
// binaurally with per-position HRTF approximation:
//   - ITD (Woodworth interaural time difference, per azimuth)
//   - ILD (head shadow, frequency-dependent via crossover low-pass)
//   - spectral pinna notch (stronger for rear / elevated positions)
// This gives real directional cues INCLUDING HEIGHT (Z channel) — the
// thing 7.1-style virtualizers lack.
//
// Why not full HRTF convolution (like legacy VHE, 4096-tap kernels)?
// 8 positions x 2 ears = 16 convolvers is too heavy for a mobile chain
// even on ARMv8-A; the grey-box approximation below keeps the same
// perceptual cues at ~1/10 the cost. (HeSuVi/CMSS-3D class use recorded
// IRs; we synthesize the cues directly.)
//
// Input mapping (reuses existing HeadphoneSurroundParams, layout stays):
//   widening        -> spatial width (how far speakers sit from center)
//   reflection      -> ambience / diffuse reverb mix (out-of-head cue)
//   ild_strength    -> head-shadow ILD amount (0=inside head, 1=full)
//   shadow_crossover-> head-shadow crossover Hz (bass diffracts)
//   itd_amount      -> ITD scale (0=no interaural delay)
//   quality         -> master level 0..4 (legacy)
class HeadphoneSurround {
public:
    HeadphoneSurround();
    ~HeadphoneSurround() = default;

    void Process(float *samples, uint32_t frames);
    void Reset();
    void SetEnable(bool enable);
    void SetSamplingRate(uint32_t sampling_rate);
    void SetEffectLevel(uint32_t level); // 0..4 legacy

    // Decode one frame of B-format (W,X,Y,Z) to binaural (out_l, out_r).
    // PURE spatial output — no dry mix, no ambience. Exposed for tests
    // (channel isolation, front/rear/height cues).
    void RenderBFormat(float W, float X, float Y, float Z,
                       float &out_l, float &out_r, float width = 1.0f);

    // v6.18 per-parameter control (app sliders)
    void SetWidening(float value);        // 0..1 spatial width
    void SetReflection(float value);      // 0..1 ambience/diffuse mix
    void SetIldStrength(float value);     // 0..1 head-shadow ILD amount
    void SetShadowCrossover(float hz);    // Hz, 0 = default 1500
    void SetItdAmount(float value);       // 0..1 ITD scale
    void SetHeight(float value);          // 0..1 height (Z) amount

private:
    void Configure();

    struct DelayLine {
        std::array<float, 96> buf{};
        uint32_t idx = 0;
        void Reset() { buf.fill(0.0f); idx = 0; }
        void Write(float x) { buf[idx] = x; idx = (idx + 1) % buf.size(); }
        // linear-interpolated fractional delay
        float Read(float delay_samples) const {
            const uint32_t n = buf.size();
            const uint32_t i0 = (idx + n - (uint32_t)delay_samples - 1) % n;
            const uint32_t i1 = (i0 + 1) % n;
            const float frac = delay_samples - (float)(uint32_t)delay_samples;
            return buf[i0] * (1.0f - frac) + buf[i1] * frac;
        }
    };

    // Long delay line for reverb taps (up to 60 ms @48k = 2880 samples).
    // The old 96-sample line wrapped and the "18/27/45ms" ambience taps
    // were effectively ~0 delay — the ambience was diotic mid, which
    // raised interaural coherence instead of externalizing.
    struct DelayLineLong {
        // v6.26: 2880 (60ms @48k) -> 5760 (120ms @48k = 60ms @96k).
        // The ambience taps reach 52.5ms; at 96k that was 5040 samples >
        // 2880 -> silent wrap-around (no reverb tail on USB DACs at 96k).
        std::array<float, 5760> buf{};
        uint32_t idx = 0;
        void Reset() { buf.fill(0.0f); idx = 0; }
        void Write(float x) { buf[idx] = x; idx = (idx + 1) % buf.size(); }
        float Read(float delay_samples) const {
            const uint32_t n = buf.size();
            const uint32_t i0 = (idx + n - (uint32_t)delay_samples - 1) % n;
            const uint32_t i1 = (i0 + 1) % n;
            const float frac = delay_samples - (float)(uint32_t)delay_samples;
            return buf[i0] * (1.0f - frac) + buf[i1] * frac;
        }
    };

    // Virtual loudspeaker: decode coefficients + binaural HRTF approx.
    struct Speaker {
        // Ambisonics decode: spk = wc*W + xc*X + yc*Y + zc*Z
        float wc = 0.0f, xc = 0.0f, yc = 0.0f, zc = 0.0f;
        // Binaural routing: >0 -> source right, <0 -> source left, 0 center
        float azimuth = 0.0f;
        BiquadF notch;         // pinna spectral cue
        BiquadF shade;         // HF shade (rear/elevated more)
        BiquadF shadow_lp;     // head-shadow crossover
        float ild_far = 1.0f;  // far-ear head shadow (HF only)
        float itd_far = 0.0f;  // far-ear delay samples
        float ild_near = 1.0f;
        float itd_near = 0.0f;
    };

    bool enable_ = false;
    uint32_t sampling_rate_ = 48000;
    uint32_t level_ = 0;

    // v6.18 per-parameter values
    float widening_ = 0.0f;      // 0..1 spatial width
    float reflection_ = 0.0f;    // 0..1 ambience
    float ild_strength_ = 1.0f;  // 0..1
    float shadow_crossover_ = 1500.0f; // Hz
    float itd_amount_ = 1.0f;    // 0..1
    float height_ = 0.0f;        // 0..1 height (Z) amount

    std::array<Speaker, 8> spk_;            // FL,FR,BL,BR,FU,BU,LU,RU
    std::array<DelayLine, 8> delay_near_;
    std::array<DelayLine, 8> delay_far_;
    DelayLine delay_y_;
    BiquadF shadow_lp_y_;  // far-ear spectral split for the Y path

    // Diffuse reverb (ambience): taps of mid for out-of-head
    // spaciousness. v6.23: taps are read with DIFFERENT delays per ear
    // (L: 18/27/45ms, R: 21/30/50ms) and each ear gets its own all-pass
    // decorrelator — diotic (identical L/R) reverb is known to be
    // insufficient for externalization (Catic et al.), high IC keeps the
    // image inside the head. Tail tap at ~45ms sits in the 20-80ms range
    // that most strongly affects externalization (Li 2021).
    // v6.24: each tap passes a low-pass (wall/air absorption). Real
    // reflections lose HF energy with each bounce; without it the taps
    // carry full treble noise into the diffuse field = audible hiss.
    // Earlier taps brighter (11k), later taps darker (5k).
    std::array<DelayLineLong, 4> refl_;  // [0..2]=mid taps, [3]=side (widens)
    std::array<BiquadF, 4> refl_lp_;     // per-tap absorption LPF

    // 1st-order all-pass decorrelators per ear (different coefficients per
    // ear, phase-only / flat magnitude). v6.26 measured sweep on
    // music-like input: 1-stage (v6.25) corr 0.25 mono asym 0.058; 2-stage
    // corr -0.01 (great) but mono 0.18; 4-stage corr -0.39 mono 0.20.
    // ANY stronger cascade tears the mono center (each ear's reverb lands
    // in/out of phase vs dry). Single stage is the mono-safe max; the
    // frontal spectral cue below + the side tap carry the rest.
    float ap_l_hist_ = 0.0f, ap_r_hist_ = 0.0f;
    float er_mix_l_prev_ = 0.0f, er_mix_r_prev_ = 0.0f;
    float ap_l_a_ = 0.55f, ap_r_a_ = -0.45f;

    // Frontal spectral cues (externalization): notch ~7kHz + peak ~4kHz
    // on the direct/mid path — median-plane cue (Hebrank & Wright 1974;
    // Li 2021). v6.25: softened from -8/+5 dB to -5/+3.5 dB — the full
    // boost changed vocal timbre (7 kHz sibilance notch + 4 kHz presence
    // peak) and read as "tidak jernih"; the gentler curve keeps the
    // frontal cue while preserving tone. Per-channel (L/R) instances:
    // sharing one biquad's state between channels mixed the filter
    // history and broke L/R mirror symmetry.
    std::array<BiquadF, 2> front_notch_;  // ~7 kHz, ~1-octave
    std::array<BiquadF, 2> front_peak_;   // ~4 kHz, ~1/3-octave

    // v6.30c bass-diffraction crossfeed LPFs (per channel, mirror-safe).
    // bass_lp_[0] filters L, bass_lp_[1] filters R; each ear's bass is
    // added to the OPPOSITE ear so low frequencies diffract around the
    // head (Woodworth) instead of staying hard-panned.
    std::array<BiquadF, 2> bass_lp_;
};
