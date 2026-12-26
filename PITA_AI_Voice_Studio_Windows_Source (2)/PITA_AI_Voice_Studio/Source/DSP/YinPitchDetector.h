#pragma once
#include "DspTypes.h"
#include <vector>
#include <string>

namespace pita::dsp {

struct PitchDetectionResult {
    float frequencyHz = 0.0f;
    float midiNote = 0.0f;
    float confidence = 0.0f;
    bool voiced = false;
};

class YinPitchDetector {
public:
    void prepare(double sampleRate, int windowSize = 1024);
    void reset() noexcept;

    // Push mono samples; updates latest pitch estimate every hopSize samples.
    // Zero heap allocations during process().
    PitchDetectionResult processBlock(const float* monoSamples, int numSamples) noexcept;

    static float hzToMidi(float hz) noexcept;
    static float midiToHz(float midi) noexcept;
    static float quantizeMidiToScale(float midiNote, MusicalKey key, ScaleType scale) noexcept;
    static std::string midiNoteName(int midiInt);

private:
    PitchDetectionResult runYin() noexcept;

    double sampleRate_ = 48000.0;
    int windowSize_ = 1024;
    int halfWindow_ = 512;
    int hopSize_ = 256;
    int samplesSinceLastRun_ = 0;

    std::vector<float> ringBuffer_;
    int writePos_ = 0;
    std::vector<float> analysisBuffer_;
    std::vector<float> diffBuffer_;
    std::vector<float> cmndBuffer_;

    PitchDetectionResult lastResult_;
};

} // namespace pita::dsp
