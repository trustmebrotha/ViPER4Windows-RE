#include "BiquadF.h"
#include <algorithm>
#include <cmath>

BiquadF::BiquadF() {
    Reset();
}

float BiquadF::ProcessSample(const float sample) {
    const float out = sample * b0_ + x1_ * b1_ + x2_ * b2_ + y1_ * a1_ + y2_ * a2_;

    x2_ = x1_;
    x1_ = sample;
    y2_ = y1_;
    y1_ = out;

    return Flush(out);
}

void BiquadF::Reset() {
    a1_ = 0.0f;
    a2_ = 0.0f;
    b0_ = 0.0f;
    b1_ = 0.0f;
    b2_ = 0.0f;
    x1_ = 0.0f;
    x2_ = 0.0f;
    y1_ = 0.0f;
    y2_ = 0.0f;
}

void BiquadF::RefreshFilter(
    const FilterType type,
    const float gain_amp,
    const float frequency,
    const uint32_t sampling_rate,
    const float q_factor,
    const bool is_bandwidth
) {
    // Clamp pathological inputs so coefficient math cannot blow up.
    const float freq = std::max(frequency, 1.0f);
    const float sr = std::max(sampling_rate, 1u);
    float q = q_factor;
    if (q <= 0.0f) q = 0.707f;

    float gain;
    if (type == PEAK || type == LOW_SHELF || type == HIGH_SHELF) {
        gain = std::pow(10.0f, gain_amp / 40.0f);
    } else {
        gain = std::pow(10.0f, gain_amp / 20.0f);
    }
    if (gain < 1e-4f) gain = 1e-4f;
    if (gain > 1e4f) gain = 1e4f;

    const float omega = 2.0f * static_cast<float>(M_PI) * freq / sr;
    // Clamp so sin/cos are well-conditioned at the Nyquist edge.
    const float omega_clamped = std::min(omega, static_cast<float>(M_PI) * 0.98f);
    const float sin_omega = std::sin(omega_clamped);
    const float cos_omega = std::cos(omega_clamped);

    float y;
    float z;

    if (type == LOW_SHELF || type == HIGH_SHELF) {
        const float g = std::sqrt(gain);
        y = sin_omega / 2.0f
            * std::sqrt(
                (1.0f / gain + gain) * (1.0f / q - 1.0f) + 2.0f
            );
        z = g * 2.0f * y;
    } else if (is_bandwidth) {
        y = std::sinh(q * std::log(2.0f) * omega_clamped / 2.0f / sin_omega)
            * sin_omega;
        z = -1.0f;
    } else {
        y = sin_omega / (q + q);
        z = -1.0f;
    }

    float a0 = 0.0f;
    float a1 = 0.0f;
    float a2 = 0.0f;
    float b0 = 0.0f;
    float b1 = 0.0f;
    float b2 = 0.0f;

    switch (type) {
        case LOW_PASS: {
            a0 = 1.0f + y;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - y;
            b0 = (1.0f - cos_omega) / 2.0f;
            b1 = 1.0f - cos_omega;
            b2 = (1.0f - cos_omega) / 2.0f;
            break;
        }
        case HIGH_PASS: {
            a0 = 1.0f + y;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - y;
            b0 = (1.0f + cos_omega) / 2.0f;
            b1 = -(1.0f + cos_omega);
            b2 = (1.0f + cos_omega) / 2.0f;
            break;
        }
        case BAND_PASS: {
            a0 = 1.0f + y;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - y;
            b0 = y;
            b1 = 0.0f;
            b2 = -y;
            break;
        }
        case BAND_STOP: {
            a0 = 1.0f + y;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - y;
            b0 = 1.0f;
            b1 = -2.0f * cos_omega;
            b2 = 1.0f;
            break;
        }
        case ALL_PASS: {
            a0 = 1.0f + y;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - y;
            b0 = 1.0f - y;
            b1 = -2.0f * cos_omega;
            b2 = 1.0f + y;
            break;
        }
        case PEAK: {
            a0 = 1.0f + y / gain;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - y / gain;
            b0 = 1.0f + y * gain;
            b1 = -2.0f * cos_omega;
            b2 = 1.0f - y * gain;
            break;
        }
        case LOW_SHELF: {
            const float tmp1 = gain + 1.0f - (gain - 1.0f) * cos_omega;
            const float tmp2 = gain + 1.0f + (gain - 1.0f) * cos_omega;
            a1 = (gain - 1.0f + (gain + 1.0f) * cos_omega) * -2.0f;
            a2 = tmp2 - z;
            b1 = gain * 2.0f * (gain - 1.0f - (gain + 1.0f) * cos_omega);
            a0 = tmp2 + z;
            b0 = (tmp1 + z) * gain;
            b2 = (tmp1 - z) * gain;
            break;
        }
        case HIGH_SHELF: {
            const float tmp1 = gain + 1.0f + (gain - 1.0f) * cos_omega;
            const float tmp2 = gain + 1.0f - (gain - 1.0f) * cos_omega;
            a2 = tmp2 - z;
            a0 = tmp2 + z;
            a1 = (gain - 1.0f - (gain + 1.0f) * cos_omega) * 2.0f;
            b1 = gain * -2.0f * (gain - 1.0f + (gain + 1.0f) * cos_omega);
            b0 = (tmp1 + z) * gain;
            b2 = (tmp1 - z) * gain;
            break;
        }
    }

    if (std::fabs(a0) < 1e-12f) a0 = (a0 < 0.0f) ? -1e-12f : 1e-12f;
    a1_ = -(a1 / a0);
    a2_ = -(a2 / a0);
    b0_ = b0 / a0;
    b1_ = b1 / a0;
    b2_ = b2 / a0;
}
