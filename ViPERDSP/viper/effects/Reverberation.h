#pragma once

#include "../utils/CRevModel.h"
#include <cstdint>

class Reverberation {
public:
    Reverberation();

    void Process(float *buffer, uint32_t size);
    void Reset() const;

    void SetEnable(bool enable);
    void SetDamp(float value);
    void SetDry(float value);
    void SetRoomSize(float value);
    void SetWet(float value);
    void SetWidth(float value);
    // ORIGINAL V4A reverb has fixed 44.1k delay lines (no SR adaptation —
    // upstream behaviour). ViPER.cpp still calls this; keep it a no-op.
    void SetSamplingRate(uint32_t) {}

private:
    bool enable_;

    CRevModel model_;
};
