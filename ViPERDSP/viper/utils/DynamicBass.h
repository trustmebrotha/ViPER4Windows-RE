#pragma once

#include "Biquad.h"
#include "PolesFilter.h"
#include <cstdint>

class DynamicBass {
public:
    DynamicBass();

    void FilterSamples(float *samples, uint32_t size);
    void Reset();

    void SetBassGain(float value);
    void SetFilterXPassFrequency(uint32_t low, uint32_t high);
    void SetFilterYPassFrequency(uint32_t low, uint32_t high);
    void SetSideGain(float gain_x, float gain_y);
    void SetSamplingRate(uint32_t sampling_rate);

private:
    uint32_t low_freq_x_;
    uint32_t high_freq_x_;
    uint32_t low_freq_y_;
    uint32_t high_freq_y_;
    uint32_t sampling_rate_;

    float q_peak_;
    float bass_gain_;
    float side_gain_x_;
    float side_gain_y_;

    PolesFilter filter_x_;
    PolesFilter filter_y_;
    Biquad low_pass_;

    // Dynamic gain control (envelope follower): bass gain is reduced
    // adaptively while the low-frequency envelope is hot, so strong bass
    // stays round and punchy instead of dominating the mix. This is the
    // actual "dynamic" behaviour (upstream default is a static lowpass mix).
    float envelope_;
    float dyn_gain_smoothed_;
    float dyn_attack_coeff_;
    float dyn_release_coeff_;
    float dyn_threshold_;
};
