#pragma once
#include "DspTypes.h"
#include "BiquadFilter.h"
#include <vector>

namespace pita::dsp {

class VocalEnhancer {
public:
    void prepare(double sampleRate);
    void reset() noexcept;

    void process(float* monoSamples, int numSamples, const VocalEnhancerParams& params,
                 float& outCompReductionDb, float& outGateLevel, float& outLimiterReductionDb) noexcept;

private:
    void updateEqFilters(const VocalEnhancerParams& params) noexcept;

    double sampleRate_ = 48000.0;

    // Noise reduction (adaptive downward expander + hum filter)
    BiquadFilter rumbleHp_;
    float nrEnv_ = 0.0f;
    float nrGain_ = 1.0f;
    int nrHoldSamples_ = 0;

    // De-esser (split-band)
    BiquadFilter deEssBand_;
    float deEssEnv_ = 0.0f;

    // 5-Band EQ
    BiquadFilter eqHp_;
    BiquadFilter eqLow_;
    BiquadFilter eqLowMid_;
    BiquadFilter eqHighMid_;
    BiquadFilter eqAir_;
    float lastHpHz_ = -1.0f;
    float lastLow_ = -999.0f;
    float lastLowMid_ = -999.0f;
    float lastHighMid_ = -999.0f;
    float lastAir_ = -999.0f;

    // Vocal Enhancement (presence harmonic exciter)
    BiquadFilter exciterHp_;

    // Compressor
    float compEnvDb_ = -96.0f;
    float compGainDb_ = 0.0f;

    // Lookahead Brickwall Limiter
    std::vector<float> limDelay_;
    int limDelaySize_ = 0;
    int limWriteIdx_ = 0;
    float limGain_ = 1.0f;
};

} // namespace pita::dsp
