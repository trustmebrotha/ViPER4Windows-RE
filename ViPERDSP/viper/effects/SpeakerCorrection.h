#pragma once

#include "../utils/BiquadF.h"
#include <array>

// ViPER Speaker Correction (reconstructed, engine v6).
//
// Restores a balanced response on small speakers: a low-pass, a high-pass and
// a presence band-pass. Research (AudioScienceReview: KSTR/voodooless) shows
// single-driver speakers are close to minimum-phase systems, so corrections
// must be minimum-phase IIR — not linear-phase FIR (which pre-rings and adds
// latency). BiquadF (float + denormal flush) is the right IIR primitive here.
//
// v6 changes:
//   - FIXED feedback bug: old code did `out /= 2.0` and then fed that
//     halved output back through the band-pass (`band_pass.ProcessSample(out_l)`
//     with out_l already halved) — an unintended feedback path that distorted
//     the band-pass content. The band-pass now processes the ORIGINAL input.
//   - All three filter stages migrated to BiquadF (float + FTZ).
class SpeakerCorrection {
public:
    SpeakerCorrection();

    void Process(float *samples, uint32_t size);
    void Reset();

    void SetEnable(bool enable);
    void SetHighPassCutoff(uint32_t value);
    void SetLowPassCutoff(uint32_t value);
    void SetBandPassCenter(uint32_t value);
    void SetBandPassQ(float value);
    void SetSamplingRate(uint32_t sampling_rate);

private:
    void RefreshHighPass();
    void RefreshLowPass();
    void RefreshBandPass();

    bool enable_;

    uint32_t sampling_rate_;
    uint32_t hp_cutoff_;
    uint32_t lp_cutoff_;
    uint32_t bp_center_;
    float bp_q_;

    std::array<BiquadF, 2> high_pass_;
    std::array<BiquadF, 2> low_pass_;
    std::array<BiquadF, 2> band_pass_;
};
