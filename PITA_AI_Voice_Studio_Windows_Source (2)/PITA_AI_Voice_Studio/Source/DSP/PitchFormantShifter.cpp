#include "PitchFormantShifter.h"
#include <algorithm>
#include <cmath>

namespace pita::dsp {

void PitchFormantShifter::prepare(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    grainSizeSamples_ = std::max(256.0f, static_cast<float>(sampleRate_ * 0.022)); // ~22 ms grain (~11 ms avg delay)
    bufferSize_ = static_cast<int>(grainSizeSamples_ * 4.0f) + 64;
    delayLine_.assign(static_cast<size_t>(bufferSize_), 0.0f);
    reset();
}

void PitchFormantShifter::reset() noexcept {
    std::fill(delayLine_.begin(), delayLine_.end(), 0.0f);
    writeIndex_ = 0;
    phaseA_ = 0.0f;
    smoothedRatio_ = 1.0f;
    smoothedFormant_ = 0.0f;
    lastAppliedFormant_ = 999.0f;

    formantTiltLow_.reset();
    formantF1Cut_.reset();
    formantF1Boost_.reset();
    formantF2Cut_.reset();
    formantF2Boost_.reset();
    formantTiltHigh_.reset();
}

float PitchFormantShifter::readDelayCubic(float delaySamples) const noexcept {
    const float clampedDelay = std::clamp(delaySamples, 1.0f, static_cast<float>(bufferSize_ - 4));
    const float readPos = static_cast<float>(writeIndex_) - clampedDelay;
    float wrappedPos = std::fmod(readPos, static_cast<float>(bufferSize_));
    if (wrappedPos < 0.0f) wrappedPos += static_cast<float>(bufferSize_);

    const int i1 = static_cast<int>(wrappedPos);
    const float frac = wrappedPos - static_cast<float>(i1);

    const int i0 = (i1 - 1 + bufferSize_) % bufferSize_;
    const int i2 = (i1 + 1) % bufferSize_;
    const int i3 = (i1 + 2) % bufferSize_;

    const float y0 = delayLine_[static_cast<size_t>(i0)];
    const float y1 = delayLine_[static_cast<size_t>(i1)];
    const float y2 = delayLine_[static_cast<size_t>(i2)];
    const float y3 = delayLine_[static_cast<size_t>(i3)];

    // 4-point Hermite interpolation
    const float c0 = y1;
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

void PitchFormantShifter::updateFormantFilters(float formantSemitones) noexcept {
    if (std::abs(formantSemitones - lastAppliedFormant_) < 0.03f) {
        return;
    }
    lastAppliedFormant_ = formantSemitones;

    const float sr = static_cast<float>(sampleRate_);
    const float ratio = std::pow(2.0f, std::clamp(formantSemitones, -12.0f, 12.0f) / 12.0f);
    const float strength = std::min(1.0f, std::abs(formantSemitones) / 6.0f);

    // Base average vocal formants (F1 ~ 520 Hz, F2 ~ 1550 Hz)
    const float f1Base = 520.0f;
    const float f2Base = 1550.0f;
    const float f1Target = std::clamp(f1Base * ratio, 220.0f, 1200.0f);
    const float f2Target = std::clamp(f2Base * ratio, 750.0f, 3600.0f);

    const float cutDb = -4.5f * strength;
    const float boostDb = 4.5f * strength;
    const float tiltDb = std::clamp(formantSemitones * 0.55f, -6.5f, 6.5f);

    formantTiltLow_.configure(BiquadFilter::Type::LowShelf, sr, 280.0f, 0.707f, -tiltDb);
    formantF1Cut_.configure(BiquadFilter::Type::Peak, sr, f1Base, 1.4f, cutDb);
    formantF1Boost_.configure(BiquadFilter::Type::Peak, sr, f1Target, 1.4f, boostDb);
    formantF2Cut_.configure(BiquadFilter::Type::Peak, sr, f2Base, 1.6f, cutDb);
    formantF2Boost_.configure(BiquadFilter::Type::Peak, sr, f2Target, 1.6f, boostDb);
    formantTiltHigh_.configure(BiquadFilter::Type::HighShelf, sr, 3200.0f, 0.707f, tiltDb * 0.8f);
}

void PitchFormantShifter::process(const float* input, float* output, int numSamples,
                                  float pitchRatio, float formantShiftSemitones) noexcept {
    if (bufferSize_ <= 0 || input == nullptr || output == nullptr || numSamples <= 0) {
        return;
    }

    const float targetRatio = std::clamp(pitchRatio, 0.5f, 2.0f);
    const float targetFormant = std::clamp(formantShiftSemitones, -12.0f, 12.0f);
    const float coeff = 1.0f - std::exp(-1.0f / (static_cast<float>(sampleRate_) * 0.004f));
    constexpr float kMinDelay = 4.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float x = input[i];
        delayLine_[static_cast<size_t>(writeIndex_)] = x;

        smoothedRatio_ += coeff * (targetRatio - smoothedRatio_);
        smoothedFormant_ += coeff * (targetFormant - smoothedFormant_);

        float y = x;

        // Apply pitch shift when ratio deviates from 1.0
        if (std::abs(smoothedRatio_ - 1.0f) > 0.0012f) {
            const float deltaPhase = (1.0f - smoothedRatio_) / grainSizeSamples_;
            phaseA_ += deltaPhase;
            while (phaseA_ >= 1.0f) phaseA_ -= 1.0f;
            while (phaseA_ < 0.0f) phaseA_ += 1.0f;

            float phaseB = phaseA_ + 0.5f;
            if (phaseB >= 1.0f) phaseB -= 1.0f;

            const float delayA = kMinDelay + phaseA_ * grainSizeSamples_;
            const float delayB = kMinDelay + phaseB * grainSizeSamples_;

            const float sA = std::sin(kPi * phaseA_);
            const float sB = std::sin(kPi * phaseB);
            const float winA = sA * sA;
            const float winB = sB * sB;

            y = winA * readDelayCubic(delayA) + winB * readDelayCubic(delayB);
        } else {
            // Keep phase aligned smoothly for glitch-free entry
            phaseA_ = 0.0f;
        }

        // Apply vocal-tract formant warping when requested
        if (std::abs(smoothedFormant_) > 0.05f) {
            updateFormantFilters(smoothedFormant_);
            y = formantTiltLow_.processSample(y);
            y = formantF1Cut_.processSample(y);
            y = formantF1Boost_.processSample(y);
            y = formantF2Cut_.processSample(y);
            y = formantF2Boost_.processSample(y);
            y = formantTiltHigh_.processSample(y);
        }

        output[i] = y;
        writeIndex_ = (writeIndex_ + 1) % bufferSize_;
    }
}

} // namespace pita::dsp
