#pragma once
#include "BiquadFilter.h"
#include <vector>

namespace pita::dsp {

class PitchFormantShifter {
public:
    void prepare(double sampleRate);
    void reset() noexcept;

    // Process mono block in real time with ultra-low latency (~10 ms grain)
    void process(const float* input, float* output, int numSamples,
                 float pitchRatio, float formantShiftSemitones) noexcept;

private:
    float readDelayCubic(float delaySamples) const noexcept;
    void updateFormantFilters(float formantSemitones) noexcept;

    double sampleRate_ = 48000.0;
    std::vector<float> delayLine_;
    int bufferSize_ = 0;
    int writeIndex_ = 0;

    float phaseA_ = 0.0f;
    float grainSizeSamples_ = 960.0f; // ~20 ms at 48 kHz (~10 ms average latency)
    float smoothedRatio_ = 1.0f;
    float smoothedFormant_ = 0.0f;
    float lastAppliedFormant_ = 999.0f;

    // Formant shaping filter bank (spectral tilt + F1/F2/F3 envelope warp)
    BiquadFilter formantTiltLow_;
    BiquadFilter formantF1Cut_;
    BiquadFilter formantF1Boost_;
    BiquadFilter formantF2Cut_;
    BiquadFilter formantF2Boost_;
    BiquadFilter formantTiltHigh_;
};

} // namespace pita::dsp
