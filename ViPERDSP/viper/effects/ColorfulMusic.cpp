#include "ColorfulMusic.h"
#include "../constants.h"

ColorfulMusic::ColorfulMusic() :
    enabled_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE) {
    depth_surround_.SetSamplingRate(sampling_rate_);
    depth_surround_.SetStrength(0);
}

void ColorfulMusic::Process(float *samples, const uint32_t size) {
    if (!enabled_) return;
    depth_surround_.Process(samples, size);
}

void ColorfulMusic::Reset() {
    depth_surround_.SetSamplingRate(sampling_rate_);
}

void ColorfulMusic::SetEnable(const bool enable) {
    if (enabled_ != enable) {
        if (!enabled_) {
            Reset();
        }
        enabled_ = enable;
    }
}

void ColorfulMusic::SetDepthValue(const uint32_t value) {
    depth_surround_.SetStrength(value);
}

void ColorfulMusic::SetMidImageValue(const float value) {
    depth_surround_.SetMidImage(value);
}

void ColorfulMusic::SetWidenValue(const float value) {
    depth_surround_.SetWiden(value);
}

void ColorfulMusic::SetCrossover(const float hz) {
    depth_surround_.SetCrossover(hz);
}

void ColorfulMusic::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        depth_surround_.SetSamplingRate(sampling_rate_);
    }
}
