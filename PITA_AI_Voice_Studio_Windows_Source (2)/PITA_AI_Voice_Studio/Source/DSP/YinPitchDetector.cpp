#include "YinPitchDetector.h"
#include <algorithm>
#include <cmath>
#include <array>

namespace pita::dsp {

void YinPitchDetector::prepare(double sampleRate, int windowSize) {
    sampleRate_ = std::max(8000.0, sampleRate);
    // Ensure halfWindow covers down to ~62 Hz even at 48-96 kHz
    const int minWindowFor62Hz = static_cast<int>(std::ceil(sampleRate_ / 62.0)) * 2;
    windowSize_ = std::max(windowSize, minWindowFor62Hz);
    if (windowSize_ % 2 != 0) windowSize_++;
    halfWindow_ = windowSize_ / 2;
    hopSize_ = std::max(64, static_cast<int>(sampleRate_ * 0.004)); // ~4 ms update hop

    ringBuffer_.assign(static_cast<size_t>(windowSize_), 0.0f);
    analysisBuffer_.assign(static_cast<size_t>(windowSize_), 0.0f);
    diffBuffer_.assign(static_cast<size_t>(halfWindow_), 0.0f);
    cmndBuffer_.assign(static_cast<size_t>(halfWindow_), 1.0f);
    reset();
}

void YinPitchDetector::reset() noexcept {
    std::fill(ringBuffer_.begin(), ringBuffer_.end(), 0.0f);
    writePos_ = 0;
    samplesSinceLastRun_ = 0;
    lastResult_ = {};
}

PitchDetectionResult YinPitchDetector::processBlock(const float* monoSamples, int numSamples) noexcept {
    if (windowSize_ <= 0 || monoSamples == nullptr || numSamples <= 0) {
        return lastResult_;
    }

    for (int i = 0; i < numSamples; ++i) {
        ringBuffer_[static_cast<size_t>(writePos_)] = monoSamples[i];
        writePos_ = (writePos_ + 1) % windowSize_;
        samplesSinceLastRun_++;

        if (samplesSinceLastRun_ >= hopSize_) {
            samplesSinceLastRun_ = 0;
            lastResult_ = runYin();
        }
    }

    return lastResult_;
}

PitchDetectionResult YinPitchDetector::runYin() noexcept {
    PitchDetectionResult res;

    // Copy unwrapped window and check RMS energy
    double energy = 0.0;
    for (int i = 0; i < windowSize_; ++i) {
        const int idx = (writePos_ + i) % windowSize_;
        const float s = ringBuffer_[static_cast<size_t>(idx)];
        analysisBuffer_[static_cast<size_t>(i)] = s;
        energy += static_cast<double>(s) * static_cast<double>(s);
    }

    const float rms = static_cast<float>(std::sqrt(energy / static_cast<double>(windowSize_)));
    if (rms < 0.0035f) { // ~ -49 dBFS noise floor
        res.voiced = false;
        res.confidence = 0.0f;
        return res;
    }

    const int minTau = std::max(2, static_cast<int>(sampleRate_ / 1150.0));
    const int maxTau = std::min(halfWindow_ - 2, static_cast<int>(sampleRate_ / 62.0));
    if (minTau >= maxTau) return res;

    // 1. Squared difference function d(tau)
    std::fill(diffBuffer_.begin(), diffBuffer_.end(), 0.0f);
    for (int tau = minTau; tau <= maxTau; ++tau) {
        double sum = 0.0;
        for (int j = 0; j < halfWindow_; ++j) {
            const float d = analysisBuffer_[static_cast<size_t>(j)] - analysisBuffer_[static_cast<size_t>(j + tau)];
            sum += static_cast<double>(d) * static_cast<double>(d);
        }
        diffBuffer_[static_cast<size_t>(tau)] = static_cast<float>(sum);
    }

    // 2. Cumulative mean normalized difference function d'(tau)
    cmndBuffer_[0] = 1.0f;
    double runningSum = 0.0;
    for (int tau = 1; tau <= maxTau; ++tau) {
        runningSum += static_cast<double>(diffBuffer_[static_cast<size_t>(tau)]);
        if (tau < minTau || runningSum <= 1e-12) {
            cmndBuffer_[static_cast<size_t>(tau)] = 1.0f;
        } else {
            cmndBuffer_[static_cast<size_t>(tau)] =
                static_cast<float>(static_cast<double>(diffBuffer_[static_cast<size_t>(tau)]) * tau / runningSum);
        }
    }

    // 3. Absolute threshold search (first dip below 0.14)
    constexpr float kThreshold = 0.14f;
    int bestTau = -1;
    for (int tau = minTau; tau <= maxTau; ++tau) {
        if (cmndBuffer_[static_cast<size_t>(tau)] < kThreshold) {
            while (tau + 1 <= maxTau &&
                   cmndBuffer_[static_cast<size_t>(tau + 1)] < cmndBuffer_[static_cast<size_t>(tau)]) {
                ++tau;
            }
            bestTau = tau;
            break;
        }
    }

    // Fallback to global minimum if no dip passed threshold
    if (bestTau < 0) {
        float minVal = 1.0f;
        for (int tau = minTau; tau <= maxTau; ++tau) {
            if (cmndBuffer_[static_cast<size_t>(tau)] < minVal) {
                minVal = cmndBuffer_[static_cast<size_t>(tau)];
                bestTau = tau;
            }
        }
        if (minVal > 0.32f || bestTau < 0) {
            res.voiced = false;
            res.confidence = std::clamp(1.0f - minVal, 0.0f, 1.0f);
            return res;
        }
    }

    // 4. Parabolic interpolation around bestTau
    float refinedTau = static_cast<float>(bestTau);
    if (bestTau > minTau && bestTau < maxTau) {
        const float y0 = cmndBuffer_[static_cast<size_t>(bestTau - 1)];
        const float y1 = cmndBuffer_[static_cast<size_t>(bestTau)];
        const float y2 = cmndBuffer_[static_cast<size_t>(bestTau + 1)];
        const float denom = 2.0f * (2.0f * y1 - y2 - y0);
        if (std::abs(denom) > 1e-7f) {
            const float delta = (y2 - y0) / denom;
            refinedTau += std::clamp(delta, -0.5f, 0.5f);
        }
    }

    const float freq = static_cast<float>(sampleRate_ / std::max(1.0f, refinedTau));
    const float conf = std::clamp(1.0f - cmndBuffer_[static_cast<size_t>(bestTau)], 0.0f, 1.0f);

    res.frequencyHz = freq;
    res.midiNote = hzToMidi(freq);
    res.confidence = conf;
    res.voiced = (conf >= 0.65f && freq >= 62.0f && freq <= 1150.0f);
    return res;
}

float YinPitchDetector::hzToMidi(float hz) noexcept {
    if (hz <= 1.0f) return 0.0f;
    return 69.0f + 12.0f * std::log2(hz / 440.0f);
}

float YinPitchDetector::midiToHz(float midi) noexcept {
    return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
}

float YinPitchDetector::quantizeMidiToScale(float midiNote, MusicalKey key, ScaleType scale) noexcept {
    if (midiNote <= 0.0f) return 0.0f;

    static constexpr std::array<int, 12> kChromatic   = {1,1,1,1,1,1,1,1,1,1,1,1};
    static constexpr std::array<int, 12> kMajor       = {1,0,1,0,1,1,0,1,0,1,0,1};
    static constexpr std::array<int, 12> kNatMinor    = {1,0,1,1,0,1,0,1,1,0,1,0};
    static constexpr std::array<int, 12> kHarmMinor   = {1,0,1,1,0,1,0,1,1,0,0,1};
    static constexpr std::array<int, 12> kPentaMajor  = {1,0,1,0,1,0,0,1,0,1,0,0};
    static constexpr std::array<int, 12> kPentaMinor  = {1,0,0,1,0,1,0,1,0,0,1,0};

    const std::array<int, 12>* mask = &kMajor;
    switch (scale) {
        case ScaleType::Chromatic:       mask = &kChromatic; break;
        case ScaleType::Major:           mask = &kMajor; break;
        case ScaleType::NaturalMinor:    mask = &kNatMinor; break;
        case ScaleType::HarmonicMinor:   mask = &kHarmMinor; break;
        case ScaleType::PentatonicMajor: mask = &kPentaMajor; break;
        case ScaleType::PentatonicMinor: mask = &kPentaMinor; break;
    }

    const int root = static_cast<int>(key) % 12;
    const int baseMidi = static_cast<int>(std::round(midiNote));

    float bestMidi = static_cast<float>(baseMidi);
    float bestDist = 100.0f;

    for (int offset = -6; offset <= 6; ++offset) {
        const int candidate = baseMidi + offset;
        int pitchClass = (candidate - root) % 12;
        if (pitchClass < 0) pitchClass += 12;

        if ((*mask)[static_cast<size_t>(pitchClass)] == 1) {
            const float dist = std::abs(static_cast<float>(candidate) - midiNote);
            if (dist < bestDist) {
                bestDist = dist;
                bestMidi = static_cast<float>(candidate);
            }
        }
    }

    return bestMidi;
}

std::string YinPitchDetector::midiNoteName(int midiInt) {
    static constexpr const char* kNames[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    if (midiInt <= 0) return "--";
    int pc = midiInt % 12;
    if (pc < 0) pc += 12;
    int octave = (midiInt / 12) - 1;
    return std::string(kNames[pc]) + std::to_string(octave);
}

} // namespace pita::dsp
