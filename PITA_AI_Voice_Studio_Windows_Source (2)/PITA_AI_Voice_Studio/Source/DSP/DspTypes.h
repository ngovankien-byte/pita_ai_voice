#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace pita::dsp {

enum class MusicalKey : int {
    C = 0, Cs, D, Ds, E, F, Fs, G, Gs, A, As, B
};

enum class ScaleType : int {
    Chromatic = 0,
    Major,
    NaturalMinor,
    HarmonicMinor,
    PentatonicMajor,
    PentatonicMinor
};

enum class ReverbMode : int {
    Studio = 0,
    Hall,
    Karaoke
};

enum class AiVoiceProfileId : int {
    Custom = 0,
    DeepMale,        // Giọng nam trầm
    BrightMale,      // Giọng nam sáng
    ClearFemale,     // Giọng nữ trong trẻo
    RichFemale,      // Giọng nữ dày
    StudioVocal,     // Giọng hát phòng thu
    LiveVocal,       // Giọng hát live
    ProKaraoke       // Giọng karaoke chuyên nghiệp
};

struct AutoTuneParams {
    bool enabled = true;
    MusicalKey key = MusicalKey::C;
    ScaleType scale = ScaleType::Major;
    float retuneSpeedMs = 25.0f;       // 0 ms (hard) .. 200 ms (smooth)
    float naturalness = 0.55f;         // 0.0 (robotic) .. 1.0 (preserves vibrato/expression)
    float pitchShiftSemitones = 0.0f;  // -12 .. +12
    float formantShiftSemitones = 0.0f;// -12 .. +12
};

struct VocalEnhancerParams {
    bool noiseReductionEnabled = true;
    float noiseReductionAmount = 0.45f; // 0 .. 1

    bool deEsserEnabled = true;
    float deEsserAmount = 0.40f;        // 0 .. 1

    bool compressorEnabled = true;
    float compThresholdDb = -18.0f;     // -45 .. 0 dB
    float compRatio = 3.5f;             // 1 .. 16
    float compAttackMs = 8.0f;          // 0.5 .. 60 ms
    float compReleaseMs = 110.0f;       // 20 .. 500 ms
    float compMakeupDb = 3.0f;          // 0 .. 18 dB

    bool eqEnabled = true;
    float eqHighPassHz = 85.0f;         // 20 .. 250 Hz
    float eqLowGainDb = 0.0f;           // 120 Hz shelf (-12 .. +12)
    float eqLowMidGainDb = 0.0f;        // 380 Hz peak (-12 .. +12)
    float eqHighMidGainDb = 1.5f;       // 3200 Hz peak (-12 .. +12)
    float eqAirGainDb = 2.0f;           // 10500 Hz shelf (-12 .. +12)

    float vocalEnhancement = 0.35f;     // 0 .. 1 (harmonic clarity & presence)

    bool limiterEnabled = true;
    float limiterCeilingDb = -0.3f;     // -6 .. -0.1 dBFS
};

struct VocalEffectsParams {
    // Echo
    float echoMix = 0.0f;               // 0 .. 1
    float echoTimeMs = 260.0f;          // 60 .. 800 ms
    float echoFeedback = 0.35f;         // 0 .. 0.85

    // Stereo Delay
    float delayMix = 0.12f;             // 0 .. 1
    float delayTimeLMs = 320.0f;        // 40 .. 1000 ms
    float delayTimeRMs = 480.0f;        // 40 .. 1000 ms
    float delayFeedback = 0.32f;        // 0 .. 0.85

    // Reverb (Hall, Studio, Karaoke)
    ReverbMode reverbMode = ReverbMode::Studio;
    float reverbMix = 0.22f;            // 0 .. 1
    float reverbSize = 0.55f;           // 0 .. 1
    float reverbDamping = 0.45f;        // 0 .. 1

    // Modulation & Width
    float chorusMix = 0.0f;             // 0 .. 1
    float chorusRateHz = 0.9f;          // 0.1 .. 5 Hz
    float chorusDepth = 0.45f;          // 0 .. 1

    float flangerMix = 0.0f;            // 0 .. 1
    float flangerRateHz = 0.35f;        // 0.05 .. 3 Hz

    float doublerMix = 0.15f;           // 0 .. 1

    // Color / Tone Macros
    float bassBoostDb = 0.0f;           // 0 .. +12 dB
    float trebleBoostDb = 0.0f;         // 0 .. +12 dB
    float warmVoice = 0.25f;            // 0 .. 1
    float brightVoice = 0.20f;          // 0 .. 1
    float deepVoice = 0.0f;             // 0 .. 1
};

struct MixerParams {
    float micGainDb = 0.0f;             // -24 .. +24 dB
    float musicGainDb = -3.0f;          // -60 .. +12 dB
    float masterGainDb = 0.0f;          // -24 .. +12 dB
    bool micMuted = false;
    bool monitorEnabled = true;
    bool obsLivestreamMode = false;     // Dedicated clean broadcast ceiling & mono-safe stereo
};

struct StudioDspParams {
    AiVoiceProfileId activeProfile = AiVoiceProfileId::StudioVocal;
    AutoTuneParams autoTune;
    VocalEnhancerParams enhancer;
    VocalEffectsParams effects;
    MixerParams mixer;
};

struct DspTelemetry {
    float detectedFreqHz = 0.0f;
    float detectedMidiNote = 0.0f;
    float targetMidiNote = 0.0f;
    float pitchCorrectionCents = 0.0f;
    float pitchConfidence = 0.0f;
    bool voiced = false;

    float inputPeakDb = -96.0f;
    float outputPeakDb = -96.0f;
    float compGainReductionDb = 0.0f;
    float gateOpenLevel = 1.0f;
    float limiterReductionDb = 0.0f;
    float cpuLoadPercent = 0.0f;
};

} // namespace pita::dsp
