#pragma once

#include <array>
#include <cstdint>

#ifndef VERSION_CODE
#define VERSION_CODE 00000000
#endif
#ifndef VERSION_NAME
#define VERSION_NAME "0.0.0"
#endif

#define COMMAND_CODE_GET 0x01
#define COMMAND_CODE_SET 0x02

namespace viper::params {

constexpr int kParamResetAllEffects = 0x10101;

constexpr int kParamMasterLimiterEnable = 0x10113;
constexpr int kParamMasterLimiterThreshold = 0x10110;
constexpr int kParamMasterLimiterOutputVolume = 0x10111;
constexpr int kParamMasterLimiterChannelPan = 0x10112;

constexpr int kParamPlaybackGainControlEnable = 0x10120;
constexpr int kParamPlaybackGainControlStrength = 0x10121;
constexpr int kParamPlaybackGainControlMaxGain = 0x10122;
constexpr int kParamPlaybackGainControlOutputThreshold = 0x10123;

constexpr int kParamLufsEnable = 0x10130;
constexpr int kParamLufsTarget = 0x10131;
constexpr int kParamLufsMaxGain = 0x10132;
constexpr int kParamLufsSpeed = 0x10133;

constexpr int kParamFetCompressorEnable = 0x10140;
constexpr int kParamFetCompressorThreshold = 0x10141;
constexpr int kParamFetCompressorRatio = 0x10142;
constexpr int kParamFetCompressorKnee = 0x10143;
constexpr int kParamFetCompressorKneeAuto = 0x10144;
constexpr int kParamFetCompressorGain = 0x10145;
constexpr int kParamFetCompressorGainAuto = 0x10146;
constexpr int kParamFetCompressorAttack = 0x10147;
constexpr int kParamFetCompressorAttackAuto = 0x10148;
constexpr int kParamFetCompressorRelease = 0x10149;
constexpr int kParamFetCompressorReleaseAuto = 0x1014A;
constexpr int kParamFetCompressorKneeMulti = 0x1014B;
constexpr int kParamFetCompressorMaxAttack = 0x1014C;
constexpr int kParamFetCompressorMaxRelease = 0x1014D;
constexpr int kParamFetCompressorCrest = 0x1014E;
constexpr int kParamFetCompressorAdapt = 0x1014F;
constexpr int kParamFetCompressorNoClip = 0x10150;

constexpr int kParamBassEnable = 0x10160;
constexpr int kParamBassMode = 0x10161;
constexpr int kParamBassFrequency = 0x10162;
constexpr int kParamBassGain = 0x10163;
constexpr int kParamBassAntiPop = 0x10164;

constexpr int kParamBassMonoEnable = 0x10170;
constexpr int kParamBassMonoMode = 0x10171;
constexpr int kParamBassMonoFrequency = 0x10172;
constexpr int kParamBassMonoGain = 0x10173;
constexpr int kParamBassMonoAntiPop = 0x10174;

constexpr int kParamPsychoacousticBassEnable = 0x10180;
constexpr int kParamPsychoacousticBassCutoff = 0x10181;
constexpr int kParamPsychoacousticBassIntensity = 0x10182;
constexpr int kParamPsychoacousticBassHarmonicOrder = 0x10183;
constexpr int kParamPsychoacousticBassOriginalLevel = 0x10184;

constexpr int kParamSpectrumExtensionEnable = 0x10190;
constexpr int kParamSpectrumExtensionStrength = 0x10191;
constexpr int kParamSpectrumExtensionExciter = 0x10192;

constexpr int kParamEqualizerEnable = 0x101A0;
constexpr int kParamEqualizerBandLevel = 0x101A1;
constexpr int kParamEqualizerBandCount = 0x101A2;
constexpr int kParamEqualizerBandLevels = 0x101A3;

// Parametric EQ (pro, engine v6.6): block 0x102B0
constexpr int kParamParametricEqEnable = 0x102B0;
constexpr int kParamParametricEqBands = 0x102B1;  // arr: [count, t0,f0,q0,g0, t1,f1,q1,g1, ...]

constexpr int kParamConvolverEnable = 0x101B0;
constexpr int kParamConvolverSetKernel = 0x101B1;
constexpr int kParamConvolverPrepareBuffer = 0x101B2;
constexpr int kParamConvolverSetBuffer = 0x101B3;
constexpr int kParamConvolverCommitBuffer = 0x101B4;
constexpr int kParamConvolverCrossChannel = 0x101B5;

constexpr int kParamDdcEnable = 0x101C0;
constexpr int kParamDdcCoefficients = 0x101C1;

constexpr int kParamFieldSurroundEnable = 0x101D0;
constexpr int kParamFieldSurroundWidening = 0x101D1;
constexpr int kParamFieldSurroundMidImage = 0x101D2;
constexpr int kParamFieldSurroundDepth = 0x101D3;
constexpr int kParamFieldSurroundCrossover = 0x101D4;

constexpr int kParamDiffSurroundEnable = 0x101E0;
constexpr int kParamDiffSurroundDelay = 0x101E1;
constexpr int kParamDiffSurroundReverse = 0x101E2;
constexpr int kParamDiffSurroundWetDryMix = 0x101E3;
constexpr int kParamDiffSurroundLpCutoff = 0x101E4;

constexpr int kParamStereoImagerEnable = 0x101F0;
constexpr int kParamStereoImagerLowWidth = 0x101F1;
constexpr int kParamStereoImagerMidWidth = 0x101F2;
constexpr int kParamStereoImagerHighWidth = 0x101F3;
constexpr int kParamStereoImagerLowCrossover = 0x101F4;
constexpr int kParamStereoImagerHighCrossover = 0x101F5;

constexpr int kParamHeadphoneSurroundEnable = 0x10200;
constexpr int kParamHeadphoneSurroundQuality = 0x10201;
constexpr int kParamHeadphoneSurroundWidening = 0x10202;
constexpr int kParamHeadphoneSurroundReflection = 0x10203;
constexpr int kParamHeadphoneSurroundIldStrength = 0x10204;
constexpr int kParamHeadphoneSurroundShadowCrossover = 0x10205;
constexpr int kParamHeadphoneSurroundItdAmount = 0x10206;
constexpr int kParamHeadphoneSurroundHeight = 0x10207;

constexpr int kParamReverbEnable = 0x10210;
constexpr int kParamReverbRoomSize = 0x10211;
constexpr int kParamReverbWidth = 0x10212;
constexpr int kParamReverbDamp = 0x10213;
constexpr int kParamReverbWet = 0x10214;
constexpr int kParamReverbDry = 0x10215;

constexpr int kParamDynamicSystemEnable = 0x10220;
constexpr int kParamDynamicSystemXLow = 0x10221;
constexpr int kParamDynamicSystemXHigh = 0x10222;
constexpr int kParamDynamicSystemYLow = 0x10223;
constexpr int kParamDynamicSystemYHigh = 0x10224;
constexpr int kParamDynamicSystemSideGainLow = 0x10225;
constexpr int kParamDynamicSystemSideGainHigh = 0x10226;
constexpr int kParamDynamicSystemStrength = 0x10227;

constexpr int kParamClarityEnable = 0x10230;
constexpr int kParamClarityMode = 0x10231;
constexpr int kParamClarityGain = 0x10232;

constexpr int kParamCureEnable = 0x10240;
constexpr int kParamCureCrossfeedPreset = 0x10241;

constexpr int kParamTubeSimulatorEnable = 0x10250;
constexpr int kParamTubeSimulatorDrive = 0x10251; // 0..100
constexpr int kParamTubeSimulatorMix = 0x10252;   // 0..100

constexpr int kParamAnalogXEnable = 0x10260;
constexpr int kParamAnalogXMode = 0x10261;

constexpr int kParamSpeakerCorrectionEnable = 0x10270;

constexpr int kParamMultibandCompressorEnable = 0x10280;
constexpr int kParamMultibandCompressorBandCount = 0x10281;
constexpr int kParamMultibandCompressorCrossoverFrequency = 0x10282;
constexpr int kParamMultibandCompressorBandThreshold = 0x10283;
constexpr int kParamMultibandCompressorBandRatio = 0x10284;
constexpr int kParamMultibandCompressorBandKnee = 0x10285;
constexpr int kParamMultibandCompressorBandKneeAuto = 0x10286;
constexpr int kParamMultibandCompressorBandGain = 0x10287;
constexpr int kParamMultibandCompressorBandGainAuto = 0x10288;
constexpr int kParamMultibandCompressorBandAttack = 0x10289;
constexpr int kParamMultibandCompressorBandAttackAuto = 0x1028A;
constexpr int kParamMultibandCompressorBandRelease = 0x1028B;
constexpr int kParamMultibandCompressorBandReleaseAuto = 0x1028C;
constexpr int kParamMultibandCompressorBandKneeMulti = 0x1028D;
constexpr int kParamMultibandCompressorBandMaxAttack = 0x1028E;
constexpr int kParamMultibandCompressorBandMaxRelease = 0x1028F;
constexpr int kParamMultibandCompressorBandCrest = 0x10290;
constexpr int kParamMultibandCompressorBandAdapt = 0x10291;
constexpr int kParamMultibandCompressorBandNoClip = 0x10292;
constexpr int kParamMultibandCompressorBandEnable = 0x10293;

constexpr int kParamDynamicEqEnable = 0x102A0;
constexpr int kParamDynamicEqBandCount = 0x102A1;
constexpr int kParamDynamicEqBandFrequency = 0x102A2;
constexpr int kParamDynamicEqBandQ = 0x102A3;
constexpr int kParamDynamicEqBandGain = 0x102A4;
constexpr int kParamDynamicEqBandThreshold = 0x102A5;
constexpr int kParamDynamicEqBandAttack = 0x102A6;
constexpr int kParamDynamicEqBandRelease = 0x102A7;
constexpr int kParamDynamicEqBandFilterType = 0x102A8;

// ---------------------------------------------------------------------------
// New effects (reconstructed from scratch) - parameter block 0x103xx
// ---------------------------------------------------------------------------

// ViPER Fidelity (phase + harmonic compensation)
constexpr int kParamFidelityEnable = 0x10300;
constexpr int kParamFidelityStrength = 0x10301; // 0..100
constexpr int kParamFidelityMode = 0x10302;      // 0..100 (phase..harmonic)

// ViPER HD (air shelf + transient edge)
constexpr int kParamHdEnable = 0x10310;
constexpr int kParamHdStrength = 0x10311; // 0..100

// ViPER Distortion (waveshaper)
constexpr int kParamDistortionEnable = 0x10320;
constexpr int kParamDistortionType = 0x10321;  // 0 soft, 1 hard, 2 cubic
constexpr int kParamDistortionDrive = 0x10322; // 0..100
constexpr int kParamDistortionTone = 0x10323;  // 0..100
constexpr int kParamDistortionMix = 0x10324;    // 0..100

// ViPER XLOUD (smart loudness)
constexpr int kParamXloudEnable = 0x10330;
constexpr int kParamXloudStrength = 0x10331; // 0..100
constexpr int kParamXloudMaxGain = 0x10332;  // 0..100

// ViPER Vocal Power (vocal-band presence enhancer)
constexpr int kParamVocalEnable = 0x10340;
constexpr int kParamVocalStrength = 0x10341; // 0..100
constexpr int kParamVocalMode = 0x10342;     // 0 body, 1 presence, 2 clarity, 3 power
constexpr int kParamVocalMix = 0x10343;      // 0..100
constexpr int kParamVocalWidth = 0x10344;    // 0..100 (0 mid/side, 100 full stereo)
constexpr int kParamVocalDeEsser = 0x10345;  // 0..100 (sibilance reduction)

// EqualLoudness (ISO 226:2003 loudness compensation), block 0x10350
constexpr int kParamEqualLoudnessEnable = 0x10350;
constexpr int kParamEqualLoudnessVolume = 0x10351;  // 0..100 (playback loudness estimate)
constexpr int kParamEqualLoudnessStrength = 0x10352; // 0..100 (default 70)
constexpr int kParamEqualLoudnessPhonRef = 0x10353;  // 40..90 (default 80)

} // namespace viper::params

namespace viper {

struct MasterLimiterParams {
    bool enable = true;         // false = limiter bypassed entirely
    float threshold = 1.0f;     // 0..1
    float output_volume = 1.0f; // 0..1
    float channel_pan = 0.0f;   // -1..+1

    bool operator==(const MasterLimiterParams &other) const {
        return enable == other.enable && threshold == other.threshold
               && output_volume == other.output_volume
               && channel_pan == other.channel_pan;
    }
};

struct PlaybackGainControlParams {
    bool enable = false;
    float strength = 0.0f;         // 0..1
    float max_gain = 0.0f;         // 0..1
    float output_threshold = 0.0f; // 0..1

    bool operator==(const PlaybackGainControlParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && strength == other.strength
               && max_gain == other.max_gain
               && output_threshold == other.output_threshold;
    }
};

struct LufsParams {
    bool enable = false;
    float target = 0.0f;
    float max_gain = 0.0f; // dB
    int speed = 0;

    bool operator==(const LufsParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && target == other.target
               && max_gain == other.max_gain && speed == other.speed;
    }
};

struct FetCompressorParams {
    bool enable = false;
    float threshold = 0.0f; // 0..1
    float ratio = 0.0f;     // 0..1
    float knee = 0.0f;      // 0..1
    bool knee_auto = false;
    float gain = 0.0f; // 0..1
    bool gain_auto = false;
    float attack = 0.0f; // 0..1
    bool attack_auto = false;
    float release = 0.0f; // 0..1
    bool release_auto = false;
    float knee_multi = 0.0f;
    float max_attack = 0.0f;
    float max_release = 0.0f;
    float crest = 0.0f;
    float adapt = 0.0f;
    bool no_clip = false;

    bool operator==(const FetCompressorParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && threshold == other.threshold
               && ratio == other.ratio && knee == other.knee
               && knee_auto == other.knee_auto && gain == other.gain
               && gain_auto == other.gain_auto && attack == other.attack
               && attack_auto == other.attack_auto && release == other.release
               && release_auto == other.release_auto && knee_multi == other.knee_multi
               && max_attack == other.max_attack && max_release == other.max_release
               && crest == other.crest && adapt == other.adapt
               && no_clip == other.no_clip;
    }
};

struct BassParams {
    bool enable = false;
    int mode = 0;
    uint32_t frequency = 0; // Hz
    float gain = 0.0f;      // 0..1
    bool anti_pop = false;

    bool operator==(const BassParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && mode == other.mode
               && frequency == other.frequency && gain == other.gain
               && anti_pop == other.anti_pop;
    }
};

struct BassMonoParams {
    bool enable = false;
    int mode = 0;
    uint32_t frequency = 0;
    float gain = 0.0f;
    bool anti_pop = false;

    bool operator==(const BassMonoParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && mode == other.mode
               && frequency == other.frequency && gain == other.gain
               && anti_pop == other.anti_pop;
    }
};

struct PsychoacousticBassParams {
    bool enable = false;
    uint32_t cutoff = 0; // Hz
    uint32_t intensity = 0;
    uint32_t harmonic_order = 0;
    uint32_t original_level = 0;

    bool operator==(const PsychoacousticBassParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && cutoff == other.cutoff
               && intensity == other.intensity && harmonic_order == other.harmonic_order
               && original_level == other.original_level;
    }
};

struct SpectrumExtensionParams {
    bool enable = false;
    int strength = 0;
    float exciter = 0.0f; // 0..1

    bool operator==(const SpectrumExtensionParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && strength == other.strength
               && exciter == other.exciter;
    }
};

struct EqualizerParams {
    bool enable = false;
    uint32_t band_count = 0;
    std::array<float, 31> band_levels{};

    bool operator==(const EqualizerParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && band_count == other.band_count
               && band_levels == other.band_levels;
    }
};

// Parametric EQ band: RBJ biquad with arbitrary frequency/Q/gain.
struct PeqBand {
    int type = 0;      // 0=PEAK 1=LOW_SHELF 2=HIGH_SHELF 3=LOW_PASS 4=HIGH_PASS
    float freq = 1000.0f;
    float q = 0.707f;
    float gain_db = 0.0f;
};

struct ParametricEqParams {
    bool enable = false;
    uint32_t band_count = 0;
    std::array<PeqBand, 8> bands{};

    bool operator==(const ParametricEqParams &other) const {
        if (!enable && !other.enable) return true;
        if (enable != other.enable || band_count != other.band_count) return false;
        for (uint32_t i = 0; i < band_count; i++) {
            if (bands[i].type != other.bands[i].type
                || bands[i].freq != other.bands[i].freq
                || bands[i].q != other.bands[i].q
                || bands[i].gain_db != other.bands[i].gain_db) {
                return false;
            }
        }
        return true;
    }
};

struct ConvolverParams {
    bool enable = false;
    float cross_channel = 0.0f; // 0..1

    bool operator==(const ConvolverParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && cross_channel == other.cross_channel;
    }
};

using BiquadSection = std::array<float, 5>;

struct DdcParams {
    bool enable = false;

    bool operator==(const DdcParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable;
    }
};

struct FieldSurroundParams {
    bool enable = false;
    float widening = 0.0f;  // 0..1
    float mid_image = 0.0f; // 0..1
    short depth = 0;
    float crossover = 200.0f; // Hz, bass mono protection point

    bool operator==(const FieldSurroundParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && widening == other.widening
               && mid_image == other.mid_image && depth == other.depth
               && crossover == other.crossover;
    }
};

struct DiffSurroundParams {
    bool enable = false;
    float delay = 0.0f; // 0..1
    bool reverse = false;
    float wet_dry_mix = 0.0f; // 0..1
    float lp_cutoff = 0.0f;   // Hz

    bool operator==(const DiffSurroundParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && delay == other.delay && reverse == other.reverse
               && wet_dry_mix == other.wet_dry_mix && lp_cutoff == other.lp_cutoff;
    }
};

struct StereoImagerParams {
    bool enable = false;
    float low_width = 0.0f;      // percent: 0..200
    float mid_width = 0.0f;      // percent: 0..200
    float high_width = 0.0f;     // percent: 0..200
    float low_crossover = 0.0f;  // Hz
    float high_crossover = 0.0f; // Hz

    bool operator==(const StereoImagerParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && low_width == other.low_width
               && mid_width == other.mid_width && high_width == other.high_width
               && low_crossover == other.low_crossover
               && high_crossover == other.high_crossover;
    }
};

struct HeadphoneSurroundParams {
    bool enable = false;
    int quality = 0;           // 0..4 legacy master level
    float widening = 0.0f;     // 0..1 rear upmix depth (overrides level)
    float reflection = 0.0f;   // 0..1 early-reflection mix (overrides level)
    float ild_strength = 0.0f; // 0..1 head-shadow ILD amount (1 = full)
    float shadow_crossover = 0.0f; // Hz, 0 = default 1500
    float itd_amount = 0.0f;   // 0..1 ITD scale (1 = full Woodworth)
    float height = 0.0f;       // 0..1 height (Z) amount (1 = full)

    bool operator==(const HeadphoneSurroundParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && quality == other.quality
               && widening == other.widening && reflection == other.reflection
               && ild_strength == other.ild_strength
               && shadow_crossover == other.shadow_crossover
               && itd_amount == other.itd_amount;
    }
};

struct ReverbParams {
    bool enable = false;
    float room_size = 0.0f; // 0..1
    float width = 0.0f;     // 0..1
    float damp = 0.0f;      // 0..1
    float wet = 0.0f;       // 0..1
    float dry = 0.0f;       // 0..1

    bool operator==(const ReverbParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && room_size == other.room_size
               && width == other.width && damp == other.damp && wet == other.wet
               && dry == other.dry;
    }
};

struct DynamicSystemParams {
    bool enable = false;
    int x_coeff_low = 0;
    int x_coeff_high = 0;
    int y_coeff_low = 0;
    int y_coeff_high = 0;
    float side_gain_low = 0.0f;  // 0..1
    float side_gain_high = 0.0f; // 0..1
    float strength = 0.0f;       // 0..1

    bool operator==(const DynamicSystemParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && x_coeff_low == other.x_coeff_low
               && x_coeff_high == other.x_coeff_high && y_coeff_low == other.y_coeff_low
               && y_coeff_high == other.y_coeff_high
               && side_gain_low == other.side_gain_low
               && side_gain_high == other.side_gain_high && strength == other.strength;
    }
};

struct ClarityParams {
    bool enable = false;
    int mode = 0; // 0..1
    float gain = 0.0f;

    bool operator==(const ClarityParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && mode == other.mode && gain == other.gain;
    }
};

struct CureParams {
    bool enable = false;
    int crossfeed_preset = 0; // 0..2

    bool operator==(const CureParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && crossfeed_preset == other.crossfeed_preset;
    }
};

struct TubeSimulatorParams {
    bool enable = false;
    uint32_t drive = 40; // 0..100
    uint32_t mix = 60;   // 0..100

    bool operator==(const TubeSimulatorParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && drive == other.drive
               && mix == other.mix;
    }
};

struct AnalogXParams {
    bool enable = false;
    int mode = 0;

    bool operator==(const AnalogXParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && mode == other.mode;
    }
};

struct SpeakerCorrectionParams {
    bool enable = false;

    bool operator==(const SpeakerCorrectionParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable;
    }
};

struct MultibandCompressorBandParams {
    bool enable = false;
    float threshold = 0.0f;
    float ratio = 0.0f;
    float knee = 0.0f;
    bool knee_auto = false;
    float gain = 0.0f;
    bool gain_auto = false;
    float attack = 0.0f;
    bool attack_auto = false;
    float release = 0.0f;
    bool release_auto = false;
    float knee_multi = 0.0f;
    float max_attack = 0.0f;
    float max_release = 0.0f;
    float crest = 0.0f;
    float adapt = 0.0f;
    bool no_clip = false;

    bool operator==(const MultibandCompressorBandParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && threshold == other.threshold
               && ratio == other.ratio && knee == other.knee
               && knee_auto == other.knee_auto && gain == other.gain
               && gain_auto == other.gain_auto && attack == other.attack
               && attack_auto == other.attack_auto && release == other.release
               && release_auto == other.release_auto && knee_multi == other.knee_multi
               && max_attack == other.max_attack && max_release == other.max_release
               && crest == other.crest && adapt == other.adapt
               && no_clip == other.no_clip;
    }
};

struct MultibandCompressorParams {
    bool enable = false;
    uint32_t band_count = 0;
    std::array<float, 5> crossover_frequencies{}; // Hz
    std::array<MultibandCompressorBandParams, 5> bands{};

    bool operator==(const MultibandCompressorParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && band_count == other.band_count
               && crossover_frequencies == other.crossover_frequencies
               && bands == other.bands;
    }
};

struct DynamicEqBandParams {
    float frequency = 0.0f; // Hz
    float q = 0.0f;
    float gain = 0.0f;      // dB
    float threshold = 0.0f; // dB
    float attack = 0.0f;    // ms
    float release = 0.0f;   // ms
    int filter_type = 0;

    bool operator==(const DynamicEqBandParams &other) const {
        return frequency == other.frequency && q == other.q && gain == other.gain
               && threshold == other.threshold && attack == other.attack
               && release == other.release && filter_type == other.filter_type;
    }
};

struct DynamicEqParams {
    bool enable = false;
    uint32_t band_count = 0;
    std::array<DynamicEqBandParams, 10> bands{};

    bool operator==(const DynamicEqParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && band_count == other.band_count
               && bands == other.bands;
    }
};

struct FidelityParams {
    bool enable = false;
    uint32_t strength = 0; // 0..100
    uint32_t mode = 50;    // 0..100 (phase..harmonic balance)

    bool operator==(const FidelityParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && strength == other.strength
               && mode == other.mode;
    }
};

struct HdParams {
    bool enable = false;
    uint32_t strength = 0; // 0..100

    bool operator==(const HdParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && strength == other.strength;
    }
};

struct DistortionParams {
    bool enable = false;
    uint32_t type = 0;  // 0 soft, 1 hard, 2 cubic
    uint32_t drive = 0; // 0..100
    uint32_t tone = 100; // 0..100
    uint32_t mix = 100;  // 0..100

    bool operator==(const DistortionParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && type == other.type
               && drive == other.drive && tone == other.tone && mix == other.mix;
    }
};

struct XLoudParams {
    bool enable = false;
    uint32_t strength = 0;  // 0..100
    uint32_t max_gain = 50; // 0..100

    bool operator==(const XLoudParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && strength == other.strength
               && max_gain == other.max_gain;
    }
};

struct VocalParams {
    bool enable = false;
    uint32_t strength = 60; // 0..100
    uint32_t mode = 1;      // 0 body, 1 presence, 2 clarity, 3 power
    uint32_t mix = 100;     // 0..100
    uint32_t width = 0;     // 0..100 (0 mid/side, 100 full stereo)
    uint32_t deesser = 30;  // 0..100 (sibilance reduction)

    bool operator==(const VocalParams &other) const {
        if (!enable && !other.enable) return true;
        return enable == other.enable && strength == other.strength
               && mode == other.mode && mix == other.mix
               && width == other.width && deesser == other.deesser;
    }
};

struct ViPERParams {
    MasterLimiterParams master_limiter;
    PlaybackGainControlParams playback_gain_control;
    LufsParams lufs;
    FetCompressorParams fet_compressor;
    BassParams bass;
    BassMonoParams bass_mono;
    PsychoacousticBassParams psychoacoustic_bass;
    SpectrumExtensionParams spectrum_extension;
    EqualizerParams equalizer;
    ParametricEqParams parametric_eq;
    ConvolverParams convolver;
    DdcParams ddc;
    FieldSurroundParams field_surround;
    DiffSurroundParams diff_surround;
    StereoImagerParams stereo_imager;
    HeadphoneSurroundParams headphone_surround;
    ReverbParams reverb;
    DynamicSystemParams dynamic_system;
    ClarityParams clarity;
    CureParams cure;
    TubeSimulatorParams tube_simulator;
    AnalogXParams analog_x;
    SpeakerCorrectionParams speaker_correction;
    MultibandCompressorParams multiband_compressor;
    DynamicEqParams dynamic_eq;
    FidelityParams fidelity;
    HdParams hd;
    DistortionParams distortion;
    XLoudParams xloud;
    VocalParams vocal;
};

} // namespace viper
