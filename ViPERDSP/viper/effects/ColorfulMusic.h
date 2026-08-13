#pragma once

#include "../utils/DepthSurround.h"

// ColorfulMusic = FieldSurround wrapper (single engine since v8).
// The v8 engine implements the full professional surround graph
// (crossfeed + rear ambience + reflections + diffuse) internally;
// this class only forwards the app parameters.

class ColorfulMusic {
public:
    ColorfulMusic();

    void Process(float *samples, uint32_t size);

    void Reset();

    void SetEnable(bool enable);
    void SetDepthValue(uint32_t value);
    void SetMidImageValue(float value);
    void SetWidenValue(float value);
    void SetCrossover(float hz);
    void SetSamplingRate(uint32_t sampling_rate);

private:
    bool enabled_;
    uint32_t sampling_rate_;

    DepthSurround depth_surround_;
};
