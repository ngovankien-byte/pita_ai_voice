#include "VocalEnhancer.h"
#include <algorithm>
#include <cmath>

namespace pita::dsp {

void VocalEnhancer::prepare(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    limDelaySize_ = std::max(16, static_cast<int>(sampleRate_ * 0.0015)); // 1.5 ms lookahead
    limDelay_.assign(static_cast<size_t>(limDelaySize_), 0.0f);
    reset();
}

void VocalEnhancer::reset() noexcept {
    const float sr = static_cast<float>(sampleRate_);
    rumbleHp_.configure(BiquadFilter::Type::HighPass, sr, 75.0f, 0.707f);
    deEssBand_.configure(BiquadFilter::Type::BandPass, sr, 6800.0f, 1.8f);
    exciterHp_.configure(BiquadFilter::Type::HighPass, sr, 2400.0f, 0.707f);

    lastHpHz_ = -1.0f;
    lastLow_ = -999.0f;
    lastLowMid_ = -999.0f;
    lastHighMid_ = -999.0f;
    lastAir_ = -999.0f;

    nrEnv_ = 0.0f;
    nrGain_ = 1.0f;
    nrHoldSamples_ = 0;
    deEssEnv_ = 0.0f;
    compEnvDb_ = -96.0f;
    compGainDb_ = 0.0f;
    std::fill(limDelay_.begin(), limDelay_.end(), 0.0f);
    limWriteIdx_ = 0;
    limGain_ = 1.0f;
}

void VocalEnhancer::updateEqFilters(const VocalEnhancerParams& params) noexcept {
    const float sr = static_cast<float>(sampleRate_);
    if (std::abs(params.eqHighPassHz - lastHpHz_) > 0.5f) {
        lastHpHz_ = params.eqHighPassHz;
        eqHp_.configure(BiquadFilter::Type::HighPass, sr, params.eqHighPassHz, 0.707f);
    }
    if (std::abs(params.eqLowGainDb - lastLow_) > 0.05f) {
        lastLow_ = params.eqLowGainDb;
        eqLow_.configure(BiquadFilter::Type::LowShelf, sr, 120.0f, 0.707f, params.eqLowGainDb);
    }
    if (std::abs(params.eqLowMidGainDb - lastLowMid_) > 0.05f) {
        lastLowMid_ = params.eqLowMidGainDb;
        eqLowMid_.configure(BiquadFilter::Type::Peak, sr, 380.0f, 1.1f, params.eqLowMidGainDb);
    }
    if (std::abs(params.eqHighMidGainDb - lastHighMid_) > 0.05f) {
        lastHighMid_ = params.eqHighMidGainDb;
        eqHighMid_.configure(BiquadFilter::Type::Peak, sr, 3200.0f, 1.0f, params.eqHighMidGainDb);
    }
    if (std::abs(params.eqAirGainDb - lastAir_) > 0.05f) {
        lastAir_ = params.eqAirGainDb;
        eqAir_.configure(BiquadFilter::Type::HighShelf, sr, 10500.0f, 0.707f, params.eqAirGainDb);
    }
}

void VocalEnhancer::process(float* monoSamples, int numSamples, const VocalEnhancerParams& params,
                            float& outCompReductionDb, float& outGateLevel, float& outLimiterReductionDb) noexcept {
    if (monoSamples == nullptr || numSamples <= 0) return;

    updateEqFilters(params);

    const float sr = static_cast<float>(sampleRate_);

    // Time constants
    const float nrAttackCoeff = 1.0f - std::exp(-1.0f / (sr * 0.003f));
    const float nrReleaseCoeff = 1.0f - std::exp(-1.0f / (sr * 0.090f));
    const float nrGainReleaseCoeff = 1.0f - std::exp(-1.0f / (sr * 0.040f));
    const int nrHoldLimit = static_cast<int>(sr * 0.040f);
    const float nrThreshLin = dbToLinear(-54.0f + params.noiseReductionAmount * 24.0f); // -54 to -30 dB
    const float nrFloorGain = dbToLinear(-params.noiseReductionAmount * 44.0f);

    const float deEssAttack = 1.0f - std::exp(-1.0f / (sr * 0.0015f));
    const float deEssRelease = 1.0f - std::exp(-1.0f / (sr * 0.045f));
    const float deEssThresh = dbToLinear(-24.0f - params.deEsserAmount * 14.0f);

    const float compAttackCoeff = 1.0f - std::exp(-1.0f / (sr * std::max(0.0005f, params.compAttackMs * 0.001f)));
    const float compReleaseCoeff = 1.0f - std::exp(-1.0f / (sr * std::max(0.015f, params.compReleaseMs * 0.001f)));
    const float makeupLin = dbToLinear(params.compMakeupDb);

    const float limCeilingLin = dbToLinear(std::clamp(params.limiterCeilingDb, -6.0f, -0.05f));
    const float limReleaseCoeff = 1.0f - std::exp(-1.0f / (sr * 0.060f));

    float maxCompRed = 0.0f;
    float maxLimRed = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        float x = monoSamples[i];

        // 1. Noise Reduction (Sub-rumble HP + smooth downward expander)
        if (params.noiseReductionEnabled && params.noiseReductionAmount > 0.01f) {
            x = rumbleHp_.processSample(x);
            const float absX = std::abs(x);
            if (absX > nrEnv_) {
                nrEnv_ += nrAttackCoeff * (absX - nrEnv_);
            } else {
                nrEnv_ += nrReleaseCoeff * (absX - nrEnv_);
            }

            float targetGain = 1.0f;
            if (nrEnv_ >= nrThreshLin) {
                nrHoldSamples_ = nrHoldLimit;
                targetGain = 1.0f;
            } else if (nrHoldSamples_ > 0) {
                nrHoldSamples_--;
                targetGain = 1.0f;
            } else {
                const float ratioBelow = nrEnv_ / std::max(nrThreshLin, 1e-6f);
                const float expCurve = ratioBelow * ratioBelow * ratioBelow;
                targetGain = std::clamp(nrFloorGain + (1.0f - nrFloorGain) * expCurve, nrFloorGain, 1.0f);
            }
            const float gCoeff = (targetGain > nrGain_) ? nrAttackCoeff : nrGainReleaseCoeff;
            nrGain_ += gCoeff * (targetGain - nrGain_);
            x *= nrGain_;
        } else {
            nrGain_ = 1.0f;
        }

        // 2. De-Esser (split-band dynamic sibilance control)
        if (params.deEsserEnabled && params.deEsserAmount > 0.01f) {
            const float sib = deEssBand_.processSample(x);
            const float absSib = std::abs(sib);
            const float coeff = (absSib > deEssEnv_) ? deEssAttack : deEssRelease;
            deEssEnv_ += coeff * (absSib - deEssEnv_);

            if (deEssEnv_ > deEssThresh) {
                const float over = deEssEnv_ / std::max(deEssThresh, 1e-6f);
                const float atten = 1.0f / (1.0f + (over - 1.0f) * (1.2f + params.deEsserAmount * 2.5f));
                x = (x - sib) + sib * std::max(0.2f, atten);
            }
        }

        // 3. 5-Band Parametric EQ
        if (params.eqEnabled) {
            x = eqHp_.processSample(x);
            x = eqLow_.processSample(x);
            x = eqLowMid_.processSample(x);
            x = eqHighMid_.processSample(x);
            x = eqAir_.processSample(x);
        }

        // 4. Vocal Enhancement (subtle harmonic air + clarity)
        if (params.vocalEnhancement > 0.01f) {
            const float hi = exciterHp_.processSample(x);
            const float satHi = std::tanh(hi * (1.5f + params.vocalEnhancement * 2.5f)) * 0.6f;
            x += satHi * (params.vocalEnhancement * 0.28f);
        }

        // 5. Compressor (Soft-knee vocal dynamics)
        if (params.compressorEnabled) {
            const float levelDb = linearToDb(std::abs(x));
            const float envCoeff = (levelDb > compEnvDb_) ? compAttackCoeff : compReleaseCoeff;
            compEnvDb_ += envCoeff * (levelDb - compEnvDb_);

            const float thresh = params.compThresholdDb;
            const float ratio = std::max(1.0f, params.compRatio);
            constexpr float kneeWidth = 6.0f;

            float desiredGainDb = 0.0f;
            const float diff = compEnvDb_ - thresh;
            if (2.0f * diff < -kneeWidth) {
                desiredGainDb = 0.0f;
            } else if (2.0f * std::abs(diff) <= kneeWidth) {
                const float k = diff + kneeWidth * 0.5f;
                desiredGainDb = (1.0f / ratio - 1.0f) * (k * k) / (2.0f * kneeWidth);
            } else {
                desiredGainDb = (1.0f / ratio - 1.0f) * diff;
            }

            compGainDb_ += 0.25f * (desiredGainDb - compGainDb_);
            maxCompRed = std::max(maxCompRed, -compGainDb_);
            x *= dbToLinear(compGainDb_) * makeupLin;
        } else {
            compGainDb_ = 0.0f;
        }

        // 6. Lookahead Brickwall Limiter (Anti-clipping / Chống rè)
        if (params.limiterEnabled && limDelaySize_ > 0) {
            const float lookaheadSample = limDelay_[static_cast<size_t>(limWriteIdx_)];
            limDelay_[static_cast<size_t>(limWriteIdx_)] = x;
            limWriteIdx_ = (limWriteIdx_ + 1) % limDelaySize_;

            const float peakAbs = std::max(std::abs(x), std::abs(lookaheadSample));
            const float neededGain = (peakAbs > limCeilingLin) ? (limCeilingLin / peakAbs) : 1.0f;

            if (neededGain < limGain_) {
                limGain_ = neededGain; // Instant attack on lookahead peak
            } else {
                limGain_ += limReleaseCoeff * (1.0f - limGain_);
            }

            float limited = lookaheadSample * limGain_;
            // Hard safety soft-clip guard at ceiling
            if (std::abs(limited) > limCeilingLin) {
                limited = std::copysign(limCeilingLin, limited);
            }
            const float redDb = std::max(0.0f, -linearToDb(std::max(limGain_, 1e-4f)));
            maxLimRed = std::max(maxLimRed, redDb);
            x = limited;
        }

        monoSamples[i] = x;
    }

    outCompReductionDb = maxCompRed;
    outGateLevel = nrGain_;
    outLimiterReductionDb = maxLimRed;
}

} // namespace pita::dsp
