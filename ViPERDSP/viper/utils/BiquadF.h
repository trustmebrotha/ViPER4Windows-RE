#pragma once

#include <cstdint>

// Single-precision biquad with built-in denormal flush.
//
// Why this exists: the shared MultiBiquad keeps its state in `double`. On
// armv7 (the 32-bit audio path of e.g. RMX1821) double arithmetic is slow and
// can cause underruns when several filters run per frame. Our reconstructed
// effects run 3-6 biquads per frame per channel, so they use this float
// variant instead. It also flushes denormals (|x| < 1e-30 -> 0) which would
// otherwise burn CPU on ARM cores without FTZ/DAZ enabled.
class BiquadF {
public:
    enum FilterType {
        LOW_PASS,
        HIGH_PASS,
        BAND_PASS,
        BAND_STOP,
        ALL_PASS,
        PEAK,
        LOW_SHELF,
        HIGH_SHELF
    };

    BiquadF();

    float ProcessSample(float sample);
    void Reset();

    void RefreshFilter(
        FilterType type,
        float gain_amp,
        float frequency,
        uint32_t sampling_rate,
        float q_factor,
        bool is_bandwidth
    );

private:
    static float Flush(float v) { return (v > -1e-30f && v < 1e-30f) ? 0.0f : v; }

    float x1_;
    float x2_;
    float y1_;
    float y2_;
    float a1_;
    float a2_;
    float b0_;
    float b1_;
    float b2_;
};
