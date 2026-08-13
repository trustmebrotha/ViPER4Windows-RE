#pragma once

#include "ViPERParams.h"
#include "effects/AnalogX.h"
#include "effects/ColorfulMusic.h"
#include "effects/ViPERFidelity.h"
#include "effects/ViPERHD.h"
#include "effects/ViPERDistortion.h"
#include "effects/ViPERXLoud.h"
#include "effects/ViPERVocal.h"
#include "effects/Convolver.h"
#include "effects/Cure.h"
#include "effects/DiffSurround.h"
#include "effects/DynamicEQ.h"
#include "effects/DynamicSystem.h"
#include "effects/EqualLoudness.h"
#include "effects/FETCompressor.h"
#include "effects/IIRFilter.h"
#include "effects/ParametricEq.h"
#include "effects/LUFSTargeting.h"
#include "effects/MultibandCompressor.h"
#include "effects/PlaybackGain.h"
#include "effects/PsychoacousticBass.h"
#include "effects/Reverberation.h"
#include "effects/SoftwareLimiter.h"
#include "effects/SpeakerCorrection.h"
#include "effects/SpectrumExtend.h"
#include "effects/StereoImager.h"
#include "effects/TubeSimulator.h"
#include "effects/VHE.h"
#include "effects/HeadphoneSurround.h"
#include "effects/ViPERBass.h"
#include "effects/ViPERBassMono.h"
#include "effects/ViPERClarity.h"
#include "effects/ViPERDDC.h"
#include "utils/AdaptiveBuffer.h"
#include "utils/WaveBuffer.h"
#include <array>
#include <atomic>
#include <optional>

class ViPER {
public:
    ViPER();

    void Process(std::vector<float> &buffer, uint32_t size);
    void DispatchRawParam(
        int param, int val1, int val2, int val3, uint32_t arr_size, signed char *arr
    );

    // ---- ViPER4Windows APO compatibility aliases (upstream naming) ----
    // ViPER4WindowsAPO.cpp calls process()/DispatchCommand()/resetAllEffects()
    // on the submodule ViPERDSP. Same engine, different names — delegate.
    void process(std::vector<float> &buffer, uint32_t size) { Process(buffer, size); }
    void DispatchCommand(int param, int val1, int val2, int val3, int val4,
                         uint32_t arr_size, signed char *arr) {
        (void)val4;
        DispatchRawParam(param, val1, val2, val3, arr_size, arr);
    }
    void resetAllEffects() { ResetAllEffects(); }

    void RequestEffectsReset();
    void ResetAllEffects();

    void RequestBuffersReset();
    void ResetBuffers();

    void ApplyParams(const viper::ViPERParams &params);
    void ApplyMasterLimiter(const viper::MasterLimiterParams &p);
    void ApplyPlaybackGainControl(const viper::PlaybackGainControlParams &p);
    void ApplyLufs(const viper::LufsParams &p);
    void ApplyFetCompressor(const viper::FetCompressorParams &p);
    void ApplyBass(const viper::BassParams &p);
    void ApplyBassMono(const viper::BassMonoParams &p);
    void ApplyPsychoacousticBass(const viper::PsychoacousticBassParams &p);
    void ApplySpectrumExtension(const viper::SpectrumExtensionParams &p);
    void ApplyEqualizer(const viper::EqualizerParams &p);
    void ApplyParametricEq(const viper::ParametricEqParams &p);
    void ApplyConvolver(const viper::ConvolverParams &p);
    void ApplyDdc(const viper::DdcParams &p);
    void ApplyFieldSurround(const viper::FieldSurroundParams &p);
    void ApplyDiffSurround(const viper::DiffSurroundParams &p);
    void ApplyStereoImager(const viper::StereoImagerParams &p);
    void ApplyHeadphoneSurround(const viper::HeadphoneSurroundParams &p);
    void ApplyReverb(const viper::ReverbParams &p);
    void ApplyDynamicSystem(const viper::DynamicSystemParams &p);
    void ApplyClarity(const viper::ClarityParams &p);
    void ApplyCure(const viper::CureParams &p);
    void ApplyTubeSimulator(const viper::TubeSimulatorParams &p);
    void ApplyAnalogX(const viper::AnalogXParams &p);
    void ApplySpeakerCorrection(const viper::SpeakerCorrectionParams &p);
    void ApplyMultibandCompressor(const viper::MultibandCompressorParams &p);
    void ApplyDynamicEq(const viper::DynamicEqParams &p);
    void ApplyFidelity(const viper::FidelityParams &p);
    void ApplyHd(const viper::HdParams &p);
    void ApplyDistortion(const viper::DistortionParams &p);
    void ApplyXloud(const viper::XLoudParams &p);
    void ApplyVocal(const viper::VocalParams &p);

    // Typed Convolver kernel loader.
    std::optional<uint32_t> LoadConvolverKernel(
        const float *samples, uint32_t frame_count, uint32_t channels, uint32_t kernel_id
    );

    // Typed wrapper for the kernel-unload path.
    void UnloadConvolverKernel();

    // Typed DDC coefficient loader.
    void LoadDdcCoefficients(
        const viper::BiquadSection *sections44100,
        const viper::BiquadSection *sections48000,
        uint32_t section_count
    );

    const viper::ViPERParams &CurrentParams() const { return last_applied_; }

    [[nodiscard]] uint32_t GetSamplingRate() const { return sampling_rate_; }
    [[nodiscard]] uint64_t GetProcessedFrames() const { return process_frame_count_; }
    [[nodiscard]] uint32_t GetConvolverKernelID() const {
        return convolver_.GetKernelID();
    }

    void SetSamplingRate(const uint32_t rate) { sampling_rate_ = rate; }

private:
    // AGC (automatic gain compensation, Audeze-style): when EQ boost
    // exceeds ~3 dB the master gain is reduced so boosts don't just
    // sound "louder = better" and push into clipping.
    float agc_target_ = 1.0f;    // linear gain target from EQ boost
    float agc_smoothed_ = 1.0f;  // smoothed current gain (no zipper)
    static constexpr float kAgcSmoothingPerSample = 0.0002f;

    std::atomic<bool> pending_effects_reset_{false};
    std::atomic<bool> pending_buffers_reset_{false};

    uint32_t sampling_rate_;
    uint64_t process_frame_count_;

    float frame_scale_;
    float left_pan_;
    float right_pan_;

    // Effects
    AdaptiveBuffer adaptive_buffer_;
    WaveBuffer wave_buffer_;
    Convolver convolver_;
    VHE vhe_;
    HeadphoneSurround headphone_surround_;
    ViPERDDC viper_ddc_;
    SpectrumExtend spectrum_extend_;
    StereoImager stereo_imager_;
    IIRFilter iir_filter_;
    ParametricEq parametric_eq_;
    DynamicEQ dynamic_eq_;
    ColorfulMusic colorful_music_;
    Reverberation reverberation_;
    PlaybackGain playback_gain_;
    LUFSTargeting lufs_targeting_;
    FETCompressor fet_compressor_;
    MultibandCompressor multiband_compressor_;
    DynamicSystem dynamic_system_;
    EqualLoudness equal_loudness_;
    ViPERBass viper_bass_;
    ViPERBassMono viper_bass_mono_;
    PsychoacousticBass psychoacoustic_bass_;
    ViPERClarity viper_clarity_;
    DiffSurround diff_surround_;
    Cure cure_;
    TubeSimulator tube_simulator_;
    AnalogX analog_x_;
    SpeakerCorrection speaker_correction_;
    std::array<SoftwareLimiter, 2> software_limiters_;
    ViPERFidelity fidelity_;
    ViPERHD hd_;
    ViPERDistortion distortion_;
    ViPERXLoud xloud_;
    ViPERVocal vocal_;

    viper::ViPERParams last_applied_;
};
