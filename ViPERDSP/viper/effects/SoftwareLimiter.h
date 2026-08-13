#pragma once

#include <cstdint>

class SoftwareLimiter {
public:
    SoftwareLimiter();

    float Process(float sample);
    void Reset();
    void SetSamplingRate(uint32_t sampling_rate);

    void SetGate(float gate);
    void SetEnable(bool enable);

private:
    bool ready_;
    bool enable_ = true;

    uint32_t write_index_;

    float gate_;
    float ceiling_;
    float target_gain_;
    float gain_envelope_;
    float smoothed_gain_;
    float release_coeff_;
    float prev_sample_;
    float arr256_[256];
    float arr512_[512];
};
