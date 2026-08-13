#include "MultibandCompressor.h"
#include "../constants.h"

static constexpr float kDefault3BandFreqs[] = {200.0f, 4000.0f};
static constexpr float kDefault5BandFreqs[] = {120.0f, 500.0f, 4000.0f, 8000.0f};

MultibandCompressor::MultibandCompressor() :
    enable_(false),
    sampling_rate_(VIPER_DEFAULT_SAMPLING_RATE),
    band_count_(3),
    lp8_{IIR_NOrder_BW_LH(8), IIR_NOrder_BW_LH(8), IIR_NOrder_BW_LH(8), IIR_NOrder_BW_LH(8),
         IIR_NOrder_BW_LH(8), IIR_NOrder_BW_LH(8), IIR_NOrder_BW_LH(8), IIR_NOrder_BW_LH(8)} {
    crossover_freqs_[0] = kDefault3BandFreqs[0];
    crossover_freqs_[1] = kDefault3BandFreqs[1];
    crossover_freqs_[2] = 0.0f;
    crossover_freqs_[3] = 0.0f;

    for (uint32_t i = 0; i < kMaxBands; i++) {
        compressors_[i].SetSamplingRate(sampling_rate_);
        compressors_[i].Reset();
    }

    ConfigureCrossovers();
}

void MultibandCompressor::Process(float *samples, const uint32_t size) {
    if (!enable_) return;
    if (size == 0) return;

    const uint32_t num_crossovers = band_count_ - 1;
    const uint32_t frame_count = size * 2;

    for (uint32_t b = 0; b < band_count_; b++) {
        if (band_buffers_[b].size() < frame_count) {
            band_buffers_[b].resize(frame_count);
        }
    }

    // Complementary 8th-order split: band0 = LP8(f0),
    // interior = LP8(fN)-LP8(fN-1), last = x - LP8(fLast). Flat sum.
    for (uint32_t i = 0; i < size; i++) {
        const float in_l = samples[2 * i];
        const float in_r = samples[2 * i + 1];

        float lp_prev_l = 0.0f;
        float lp_prev_r = 0.0f;

        for (uint32_t b = 0; b < band_count_; b++) {
            float band_l;
            float band_r;
            if (b < num_crossovers) {
                const float lp_l = FilterLH(lp8_[b * 2], in_l);
                const float lp_r = FilterLH(lp8_[b * 2 + 1], in_r);
                band_l = lp_l - lp_prev_l;
                band_r = lp_r - lp_prev_r;
                lp_prev_l = lp_l;
                lp_prev_r = lp_r;
            } else {
                // Last band: everything above the highest crossover.
                band_l = in_l - lp_prev_l;
                band_r = in_r - lp_prev_r;
            }
            band_buffers_[b][2 * i] = band_l;
            band_buffers_[b][2 * i + 1] = band_r;
        }
    }

    for (uint32_t b = 0; b < band_count_; b++) {
        compressors_[b].Process(band_buffers_[b].data(), size);
    }

    for (uint32_t i = 0; i < frame_count; i += 2) {
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        for (uint32_t b = 0; b < band_count_; b++) {
            sum_l += band_buffers_[b][i];
            sum_r += band_buffers_[b][i + 1];
        }
        samples[i] = sum_l;
        samples[i + 1] = sum_r;
    }
}

void MultibandCompressor::Reset() {
    for (uint32_t i = 0; i < kMaxBands; i++) {
        compressors_[i].Reset();
    }

    for (auto &lp : lp8_) lp.Mute();
    ConfigureCrossovers();
}

void MultibandCompressor::SetEnable(const bool enable) {
    if (enable_ != enable) {
        if (enable) Reset();
        enable_ = enable;
    }
}

void MultibandCompressor::SetBandCount(const uint32_t count) {
    if (count != 3 && count != 5) return;
    if (band_count_ != count) {
        band_count_ = count;
        if (count == 3) {
            crossover_freqs_[0] = kDefault3BandFreqs[0];
            crossover_freqs_[1] = kDefault3BandFreqs[1];
            crossover_freqs_[2] = 0.0f;
            crossover_freqs_[3] = 0.0f;
        } else {
            crossover_freqs_[0] = kDefault5BandFreqs[0];
            crossover_freqs_[1] = kDefault5BandFreqs[1];
            crossover_freqs_[2] = kDefault5BandFreqs[2];
            crossover_freqs_[3] = kDefault5BandFreqs[3];
        }
        Reset();
    }
}

void MultibandCompressor::SetCrossoverFrequency(
    const uint32_t index, const float frequency
) {
    const uint32_t num_crossovers = band_count_ - 1;
    if (index >= num_crossovers) return;
    if (crossover_freqs_[index] != frequency) {
        crossover_freqs_[index] = frequency;
        ConfigureCrossovers();
    }
}

void MultibandCompressor::SetSamplingRate(const uint32_t sampling_rate) {
    if (sampling_rate_ != sampling_rate) {
        sampling_rate_ = sampling_rate;
        for (uint32_t i = 0; i < kMaxBands; i++) {
            compressors_[i].SetSamplingRate(sampling_rate_);
        }
        ConfigureCrossovers();
    }
}

void MultibandCompressor::SetBandEnable(const uint32_t band, const bool enable) {
    if (band < kMaxBands) compressors_[band].SetEnable(enable);
}

void MultibandCompressor::SetBandThreshold(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetThreshold(value);
}

void MultibandCompressor::SetBandRatio(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetRatio(value);
}

void MultibandCompressor::SetBandKnee(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetKnee(value);
}

void MultibandCompressor::SetBandKneeAuto(const uint32_t band, const bool enable) {
    if (band < kMaxBands) compressors_[band].SetKneeAuto(enable);
}

void MultibandCompressor::SetBandGain(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetGain(value);
}

void MultibandCompressor::SetBandGainAuto(const uint32_t band, const bool enable) {
    if (band < kMaxBands) compressors_[band].SetGainAuto(enable);
}

void MultibandCompressor::SetBandAttack(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetAttack(value);
}

void MultibandCompressor::SetBandAttackAuto(const uint32_t band, const bool enable) {
    if (band < kMaxBands) compressors_[band].SetAttackAuto(enable);
}

void MultibandCompressor::SetBandRelease(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetRelease(value);
}

void MultibandCompressor::SetBandReleaseAuto(const uint32_t band, const bool enable) {
    if (band < kMaxBands) compressors_[band].SetReleaseAuto(enable);
}

void MultibandCompressor::SetBandKneeMulti(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetKneeMulti(value);
}

void MultibandCompressor::SetBandMaxAttack(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetMaxAttack(value);
}

void MultibandCompressor::SetBandMaxRelease(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetMaxRelease(value);
}

void MultibandCompressor::SetBandCrest(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetCrest(value);
}

void MultibandCompressor::SetBandAdapt(const uint32_t band, const float value) {
    if (band < kMaxBands) compressors_[band].SetAdapt(value);
}

void MultibandCompressor::SetBandNoClip(const uint32_t band, const bool enable) {
    if (band < kMaxBands) compressors_[band].SetNoClip(enable);
}

void MultibandCompressor::ConfigureCrossovers() {
    const uint32_t num_crossovers = band_count_ - 1;
    for (uint32_t c = 0; c < num_crossovers; c++) {
        const float freq = crossover_freqs_[c];
        if (freq <= 0.0f) continue;
        lp8_[c * 2].SetLPF(freq, sampling_rate_);
        lp8_[c * 2 + 1].SetLPF(freq, sampling_rate_);
    }
}
