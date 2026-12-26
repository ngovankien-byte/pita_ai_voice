#pragma once
#include "DspTypes.h"
#include "YinPitchDetector.h"
#include "PitchFormantShifter.h"
#include "VocalEnhancer.h"
#include "VocalEffects.h"
#include <vector>

namespace pita::dsp {

class PitaDspEngine {
public:
    void prepare(double sampleRate, int maxBlockSize);
    void reset() noexcept;

    // Process mono microphone buffer + optional stereo backing track into stereo output.
    // Also returns processed stereo vocal in outVocalL / outVocalR (for separate vocal track recording/export).
    // Real-time safe: zero heap allocations!
    void processBlock(const float* micIn,
                      const float* musicInL,
                      const float* musicInR,
                      float* outMixL,
                      float* outMixR,
                      float* outVocalL,
                      float* outVocalR,
                      int numSamples,
                      const StudioDspParams& params) noexcept;

    const DspTelemetry& getTelemetry() const noexcept { return telemetry_; }

private:
    double sampleRate_ = 48000.0;
    int maxBlockSize_ = 2048;

    YinPitchDetector pitchDetector_;
    PitchFormantShifter pitchShifter_;
    VocalEnhancer vocalEnhancer_;
    VocalEffects vocalEffects_;

    // Pre-allocated scratch buffers (zero allocation in audio thread)
    std::vector<float> workMonoA_;
    std::vector<float> workMonoB_;
    std::vector<float> workVocalL_;
    std::vector<float> workVocalR_;

    float smoothedPitchShiftSemitones_ = 0.0f;
    float smoothedTargetMidi_ = 0.0f;
    DspTelemetry telemetry_;
};

} // namespace pita::dsp
