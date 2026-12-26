#include "PitaDspEngine.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace pita::dsp {

void PitaDspEngine::prepare(double sampleRate, int maxBlockSize) {
    sampleRate_ = std::max(8000.0, sampleRate);
    maxBlockSize_ = std::max(64, maxBlockSize);

    pitchDetector_.prepare(sampleRate_, 1536);
    pitchShifter_.prepare(sampleRate_);
    vocalEnhancer_.prepare(sampleRate_);
    vocalEffects_.prepare(sampleRate_);

    workMonoA_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);
    workMonoB_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);
    workVocalL_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);
    workVocalR_.assign(static_cast<size_t>(maxBlockSize_), 0.0f);

    reset();
}

void PitaDspEngine::reset() noexcept {
    pitchDetector_.reset();
    pitchShifter_.reset();
    vocalEnhancer_.reset();
    vocalEffects_.reset();
    smoothedPitchShiftSemitones_ = 0.0f;
    smoothedTargetMidi_ = 0.0f;
    telemetry_ = {};
}

void PitaDspEngine::processBlock(const float* micIn,
                                  const float* musicInL,
                                  const float* musicInR,
                                  float* outMixL,
                                  float* outMixR,
                                  float* outVocalL,
                                  float* outVocalR,
                                  int numSamples,
                                  const StudioDspParams& params) noexcept {
    if (numSamples <= 0) return;
    const auto tStart = std::chrono::steady_clock::now();

    const int n = std::min(numSamples, maxBlockSize_);
    const float micGain = params.mixer.micMuted ? 0.0f : dbToLinear(params.mixer.micGainDb);
    const float musicGain = dbToLinear(params.mixer.musicGainDb);
    const float masterGain = dbToLinear(params.mixer.masterGainDb);

    // 1. Input Gain & Peak Meter
    float inPeak = 0.0f;
    for (int i = 0; i < n; ++i) {
        const float s = (micIn ? micIn[i] : 0.0f) * micGain;
        workMonoA_[static_cast<size_t>(i)] = s;
        inPeak = std::max(inPeak, std::abs(s));
    }
    telemetry_.inputPeakDb = linearToDb(inPeak);

    // 2. Real-time Pitch Detection (YIN)
    const PitchDetectionResult pitch = pitchDetector_.processBlock(workMonoA_.data(), n);
    telemetry_.detectedFreqHz = pitch.frequencyHz;
    telemetry_.detectedMidiNote = pitch.midiNote;
    telemetry_.pitchConfidence = pitch.confidence;
    telemetry_.voiced = pitch.voiced;

    // 3. AutoTune + Pitch Shift + Formant Shift
    float correctionSemitones = 0.0f;
    float targetMidi = pitch.midiNote;

    if (params.autoTune.enabled && pitch.voiced && pitch.midiNote > 0.0f) {
        targetMidi = YinPitchDetector::quantizeMidiToScale(
            pitch.midiNote, params.autoTune.key, params.autoTune.scale);

        const float rawDiff = targetMidi - pitch.midiNote; // in semitones (-0.5 .. +0.5 typical, up to +/-6)
        // Naturalness preserves small vibrato (< ~18 cents) and tapers correction smoothly
        const float absCents = std::abs(rawDiff) * 100.0f;
        const float vibratoDeadzone = params.autoTune.naturalness * 18.0f;
        float strength = 1.0f - params.autoTune.naturalness * 0.35f;
        if (absCents < vibratoDeadzone) {
            strength *= (absCents / std::max(1.0f, vibratoDeadzone));
        }
        correctionSemitones = rawDiff * std::clamp(strength, 0.0f, 1.0f);
    }

    telemetry_.targetMidiNote = targetMidi;
    telemetry_.pitchCorrectionCents = correctionSemitones * 100.0f;

    const float desiredTotalShift = std::clamp(
        correctionSemitones + params.autoTune.pitchShiftSemitones, -12.0f, 12.0f);

    // Retune Speed smoothing across block duration
    const float retuneTauSec = std::max(0.002f, params.autoTune.retuneSpeedMs * 0.001f);
    const float blockSec = static_cast<float>(n) / static_cast<float>(sampleRate_);
    const float alpha = 1.0f - std::exp(-blockSec / retuneTauSec);
    smoothedPitchShiftSemitones_ += alpha * (desiredTotalShift - smoothedPitchShiftSemitones_);

    const float pitchRatio = std::pow(2.0f, smoothedPitchShiftSemitones_ / 12.0f);
    pitchShifter_.process(workMonoA_.data(), workMonoB_.data(), n,
                          pitchRatio, params.autoTune.formantShiftSemitones);

    // 4. Vocal Enhancer (Noise Reduction -> De-Esser -> 5-Band EQ -> Harmonic Clarity -> Compressor -> Limiter)
    float compRed = 0.0f, gateLevel = 1.0f, limRed = 0.0f;
    vocalEnhancer_.process(workMonoB_.data(), n, params.enhancer, compRed, gateLevel, limRed);
    telemetry_.compGainReductionDb = compRed;
    telemetry_.gateOpenLevel = gateLevel;
    telemetry_.limiterReductionDb = limRed;

    // 5. Stereo Vocal Effects Rack
    vocalEffects_.process(workMonoB_.data(), workVocalL_.data(), workVocalR_.data(), n, params.effects);

    // 6. Mix, OBS/Livestream Broadcast Ceiling & Anti-Clipping Final Safety Limiter
    const float broadcastCeiling = params.mixer.obsLivestreamMode ? dbToLinear(-1.0f) : dbToLinear(-0.2f);
    float outPeak = 0.0f;

    for (int i = 0; i < n; ++i) {
        const size_t idx = static_cast<size_t>(i);
        float vL = workVocalL_[idx];
        float vR = workVocalR_[idx];

        // OBS mode tightens stereo width slightly for mono phone/stream compatibility
        if (params.mixer.obsLivestreamMode) {
            const float mid = 0.5f * (vL + vR);
            const float side = 0.5f * (vL - vR) * 0.78f;
            vL = mid + side;
            vR = mid - side;
        }

        if (outVocalL) outVocalL[i] = std::clamp(vL, -broadcastCeiling, broadcastCeiling);
        if (outVocalR) outVocalR[i] = std::clamp(vR, -broadcastCeiling, broadcastCeiling);

        const float mL = (musicInL ? musicInL[i] : 0.0f) * musicGain;
        const float mR = (musicInR ? musicInR[i] : (musicInL ? musicInL[i] : 0.0f)) * musicGain;

        const float monScale = params.mixer.monitorEnabled ? 1.0f : 0.0f;
        float mixL = (vL * monScale + mL) * masterGain;
        float mixR = (vR * monScale + mR) * masterGain;

        // Soft-knee safety clip / anti-rè guarantee
        auto safeLimit = [broadcastCeiling](float s) noexcept -> float {
            if (std::abs(s) <= broadcastCeiling * 0.9f) return s;
            return std::tanh(s / broadcastCeiling) * broadcastCeiling;
        };

        mixL = safeLimit(mixL);
        mixR = safeLimit(mixR);

        if (outMixL) outMixL[i] = mixL;
        if (outMixR) outMixR[i] = mixR;

        outPeak = std::max(outPeak, std::max(std::abs(mixL), std::abs(mixR)));
    }

    telemetry_.outputPeakDb = linearToDb(outPeak);

    const auto tEnd = std::chrono::steady_clock::now();
    const double elapsedSec = std::chrono::duration<double>(tEnd - tStart).count();
    const double budgetSec = static_cast<double>(n) / sampleRate_;
    const float instantCpu = static_cast<float>((elapsedSec / std::max(budgetSec, 1e-9)) * 100.0);
    telemetry_.cpuLoadPercent = telemetry_.cpuLoadPercent * 0.8f + instantCpu * 0.2f;
}

} // namespace pita::dsp
