#include "VocalEffects.h"
#include <algorithm>
#include <cmath>

namespace pita::dsp {

namespace {
inline float readFrac(const std::vector<float>& buf, int writeIdx, float delaySamples) noexcept {
    const int size = static_cast<int>(buf.size());
    const float clamped = std::clamp(delaySamples, 1.0f, static_cast<float>(size - 2));
    float readPos = static_cast<float>(writeIdx) - clamped;
    while (readPos < 0.0f) readPos += static_cast<float>(size);
    while (readPos >= static_cast<float>(size)) readPos -= static_cast<float>(size);
    const int i0 = static_cast<int>(readPos);
    const int i1 = (i0 + 1) % size;
    const float frac = readPos - static_cast<float>(i0);
    return buf[static_cast<size_t>(i0)] * (1.0f - frac) + buf[static_cast<size_t>(i1)] * frac;
}
} // namespace

void VocalEffects::prepare(double sampleRate) {
    sampleRate_ = std::max(8000.0, sampleRate);
    const double scale = sampleRate_ / 44100.0;

    // Max 1.2s echo & stereo delay
    const int maxDelay = static_cast<int>(sampleRate_ * 1.25) + 16;
    echoBuf_.assign(static_cast<size_t>(maxDelay), 0.0f);
    delayBufL_.assign(static_cast<size_t>(maxDelay), 0.0f);
    delayBufR_.assign(static_cast<size_t>(maxDelay), 0.0f);

    // Modulation buffer (up to 60 ms)
    const int maxMod = static_cast<int>(sampleRate_ * 0.065) + 16;
    modBufL_.assign(static_cast<size_t>(maxMod), 0.0f);
    modBufR_.assign(static_cast<size_t>(maxMod), 0.0f);

    // Reverb pre-delay (up to 120 ms)
    revPreDelay_.assign(static_cast<size_t>(sampleRate_ * 0.125) + 16, 0.0f);

    // Classic Freeverb/Moorer prime comb lengths scaled to sample rate + stereo spread
    static constexpr int kCombTunings[kNumCombs] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
    static constexpr int kApTunings[kNumAllpass] = {556, 441, 341, 225};
    constexpr int kStereoSpread = 23;

    for (int i = 0; i < kNumCombs; ++i) {
        combL_[static_cast<size_t>(i)].assign(static_cast<size_t>(std::max(16, static_cast<int>(kCombTunings[i] * scale))), 0.0f);
        combR_[static_cast<size_t>(i)].assign(static_cast<size_t>(std::max(16, static_cast<int>((kCombTunings[i] + kStereoSpread) * scale))), 0.0f);
    }
    for (int i = 0; i < kNumAllpass; ++i) {
        apL_[static_cast<size_t>(i)].assign(static_cast<size_t>(std::max(8, static_cast<int>(kApTunings[i] * scale))), 0.0f);
        apR_[static_cast<size_t>(i)].assign(static_cast<size_t>(std::max(8, static_cast<int>((kApTunings[i] + kStereoSpread) * scale))), 0.0f);
    }

    reset();
}

void VocalEffects::reset() noexcept {
    const float sr = static_cast<float>(sampleRate_);
    echoDamp_.configure(BiquadFilter::Type::LowPass, sr, 4200.0f, 0.707f);
    delayDampL_.configure(BiquadFilter::Type::LowPass, sr, 4800.0f, 0.707f);
    delayDampR_.configure(BiquadFilter::Type::LowPass, sr, 4800.0f, 0.707f);
    deepSubLp_.configure(BiquadFilter::Type::LowPass, sr, 140.0f, 0.707f);

    std::fill(echoBuf_.begin(), echoBuf_.end(), 0.0f);
    std::fill(delayBufL_.begin(), delayBufL_.end(), 0.0f);
    std::fill(delayBufR_.begin(), delayBufR_.end(), 0.0f);
    std::fill(modBufL_.begin(), modBufL_.end(), 0.0f);
    std::fill(modBufR_.begin(), modBufR_.end(), 0.0f);
    std::fill(revPreDelay_.begin(), revPreDelay_.end(), 0.0f);

    echoWrite_ = 0;
    delayWrite_ = 0;
    modWrite_ = 0;
    revPreWrite_ = 0;
    chorusLfoPhase_ = 0.0f;
    flangerLfoPhase_ = 0.0f;
    flangerPrevL_ = 0.0f;
    flangerPrevR_ = 0.0f;
    subFlipFlop_ = 1.0f;
    prevSign_ = 1.0f;

    lastBass_ = lastTreble_ = lastWarm_ = lastBright_ = lastDeep_ = -99.0f;

    for (int i = 0; i < kNumCombs; ++i) {
        std::fill(combL_[static_cast<size_t>(i)].begin(), combL_[static_cast<size_t>(i)].end(), 0.0f);
        std::fill(combR_[static_cast<size_t>(i)].begin(), combR_[static_cast<size_t>(i)].end(), 0.0f);
        combIdxL_[static_cast<size_t>(i)] = 0;
        combIdxR_[static_cast<size_t>(i)] = 0;
        combFilterStateL_[static_cast<size_t>(i)] = 0.0f;
        combFilterStateR_[static_cast<size_t>(i)] = 0.0f;
    }
    for (int i = 0; i < kNumAllpass; ++i) {
        std::fill(apL_[static_cast<size_t>(i)].begin(), apL_[static_cast<size_t>(i)].end(), 0.0f);
        std::fill(apR_[static_cast<size_t>(i)].begin(), apR_[static_cast<size_t>(i)].end(), 0.0f);
        apIdxL_[static_cast<size_t>(i)] = 0;
        apIdxR_[static_cast<size_t>(i)] = 0;
    }
}

void VocalEffects::updateToneMacros(const VocalEffectsParams& params) noexcept {
    const float sr = static_cast<float>(sampleRate_);
    if (std::abs(params.bassBoostDb - lastBass_) > 0.05f) {
        lastBass_ = params.bassBoostDb;
        bassFilter_.configure(BiquadFilter::Type::LowShelf, sr, 130.0f, 0.707f, params.bassBoostDb);
    }
    if (std::abs(params.trebleBoostDb - lastTreble_) > 0.05f) {
        lastTreble_ = params.trebleBoostDb;
        trebleFilter_.configure(BiquadFilter::Type::HighShelf, sr, 6500.0f, 0.707f, params.trebleBoostDb);
    }
    if (std::abs(params.warmVoice - lastWarm_) > 0.01f) {
        lastWarm_ = params.warmVoice;
        warmFilter_.configure(BiquadFilter::Type::Peak, sr, 210.0f, 0.85f, params.warmVoice * 4.5f);
    }
    if (std::abs(params.brightVoice - lastBright_) > 0.01f) {
        lastBright_ = params.brightVoice;
        brightPresFilter_.configure(BiquadFilter::Type::Peak, sr, 3600.0f, 1.0f, params.brightVoice * 3.8f);
        brightAirFilter_.configure(BiquadFilter::Type::HighShelf, sr, 10000.0f, 0.707f, params.brightVoice * 5.0f);
    }
    if (std::abs(params.deepVoice - lastDeep_) > 0.01f) {
        lastDeep_ = params.deepVoice;
        deepChestFilter_.configure(BiquadFilter::Type::Peak, sr, 115.0f, 0.9f, params.deepVoice * 6.0f);
    }
}

void VocalEffects::process(const float* monoInput, float* leftOut, float* rightOut,
                           int numSamples, const VocalEffectsParams& params) noexcept {
    if (!monoInput || !leftOut || !rightOut || numSamples <= 0) return;

    updateToneMacros(params);
    const float sr = static_cast<float>(sampleRate_);

    // Reverb mode tuning (Studio / Hall / Karaoke)
    float modeRoomBias = 0.0f;
    float modeDampBias = 0.0f;
    float preDelayMs = 15.0f;
    switch (params.reverbMode) {
        case ReverbMode::Studio:
            modeRoomBias = -0.05f;
            modeDampBias = 0.12f;
            preDelayMs = 14.0f;
            break;
        case ReverbMode::Hall:
            modeRoomBias = 0.18f;
            modeDampBias = -0.10f;
            preDelayMs = 34.0f;
            break;
        case ReverbMode::Karaoke:
            modeRoomBias = 0.12f;
            modeDampBias = -0.04f;
            preDelayMs = 26.0f;
            break;
    }

    const float effectiveSize = std::clamp(params.reverbSize + modeRoomBias, 0.1f, 0.96f);
    const float feedbackRoom = 0.70f + effectiveSize * 0.265f;
    const float damp = std::clamp(params.reverbDamping + modeDampBias, 0.05f, 0.90f) * 0.45f;
    const float preDelaySamples = std::clamp(preDelayMs * 0.001f * sr, 1.0f, static_cast<float>(revPreDelay_.size() - 4));

    const float echoSamples = std::clamp(params.echoTimeMs * 0.001f * sr, 4.0f, static_cast<float>(echoBuf_.size() - 4));
    const float delaySamplesL = std::clamp(params.delayTimeLMs * 0.001f * sr, 4.0f, static_cast<float>(delayBufL_.size() - 4));
    const float delaySamplesR = std::clamp(params.delayTimeRMs * 0.001f * sr, 4.0f, static_cast<float>(delayBufR_.size() - 4));

    const float chorusInc = params.chorusRateHz / sr;
    const float flangerInc = params.flangerRateHz / sr;

    for (int i = 0; i < numSamples; ++i) {
        float x = monoInput[i];

        // 1. Tone Macros (Bass Boost, Treble, Warm Voice, Bright Voice, Deep Voice)
        if (params.bassBoostDb > 0.05f) x = bassFilter_.processSample(x);
        if (params.trebleBoostDb > 0.05f) x = trebleFilter_.processSample(x);
        if (params.warmVoice > 0.01f) {
            x = warmFilter_.processSample(x);
            // Gentle asymmetric analog tube warmth
            const float drive = 1.0f + params.warmVoice * 1.4f;
            x = (1.0f - params.warmVoice * 0.3f) * x + (params.warmVoice * 0.3f) * std::tanh(x * drive + 0.04f * x * x);
        }
        if (params.brightVoice > 0.01f) {
            x = brightPresFilter_.processSample(x);
            x = brightAirFilter_.processSample(x);
        }
        if (params.deepVoice > 0.01f) {
            x = deepChestFilter_.processSample(x);
            const float lowSub = deepSubLp_.processSample(x);
            const float signNow = (lowSub >= 0.0f) ? 1.0f : -1.0f;
            if (prevSign_ < 0.0f && signNow >= 0.0f) {
                subFlipFlop_ = -subFlipFlop_;
            }
            prevSign_ = signNow;
            x += lowSub * subFlipFlop_ * (params.deepVoice * 0.25f);
        }

        // Write to stereo modulation buffer
        modBufL_[static_cast<size_t>(modWrite_)] = x;
        modBufR_[static_cast<size_t>(modWrite_)] = x;

        float l = x;
        float r = x;

        // 2. Vocal Doubler (Haas stereo micro-delay L/R)
        if (params.doublerMix > 0.01f) {
            const float dblL = readFrac(modBufL_, modWrite_, 0.013f * sr);
            const float dblR = readFrac(modBufR_, modWrite_, 0.023f * sr);
            const float m = params.doublerMix * 0.55f;
            l = l * (1.0f - 0.2f * m) + dblL * m;
            r = r * (1.0f - 0.2f * m) + dblR * m;
        }

        // 3. Chorus (quadrature LFO stereo modulated delay)
        if (params.chorusMix > 0.01f) {
            chorusLfoPhase_ += chorusInc;
            if (chorusLfoPhase_ >= 1.0f) chorusLfoPhase_ -= 1.0f;
            const float lfoL = std::sin(kTwoPi * chorusLfoPhase_);
            const float lfoR = std::cos(kTwoPi * chorusLfoPhase_);
            const float baseMs = 0.016f;
            const float depthMs = 0.005f * params.chorusDepth;
            const float chL = readFrac(modBufL_, modWrite_, (baseMs + depthMs * lfoL) * sr);
            const float chR = readFrac(modBufR_, modWrite_, (baseMs + depthMs * lfoR) * sr);
            l += chL * params.chorusMix * 0.55f;
            r += chR * params.chorusMix * 0.55f;
        }

        // 4. Flanger (short resonant comb sweep)
        if (params.flangerMix > 0.01f) {
            flangerLfoPhase_ += flangerInc;
            if (flangerLfoPhase_ >= 1.0f) flangerLfoPhase_ -= 1.0f;
            const float lfo = 0.5f + 0.5f * std::sin(kTwoPi * flangerLfoPhase_);
            const float flMs = 0.0008f + 0.0055f * lfo;
            const float tapL = readFrac(modBufL_, modWrite_, flMs * sr);
            const float tapR = readFrac(modBufR_, modWrite_, (flMs + 0.0004f) * sr);
            flangerPrevL_ = tapL + flangerPrevL_ * 0.45f;
            flangerPrevR_ = tapR + flangerPrevR_ * 0.45f;
            l += flangerPrevL_ * params.flangerMix * 0.50f;
            r += flangerPrevR_ * params.flangerMix * 0.50f;
        }

        modWrite_ = (modWrite_ + 1) % static_cast<int>(modBufL_.size());

        // 5. Echo (classic vocal slap/echo)
        if (params.echoMix > 0.005f) {
            const float delayed = readFrac(echoBuf_, echoWrite_, echoSamples);
            const float damped = echoDamp_.processSample(delayed);
            echoBuf_[static_cast<size_t>(echoWrite_)] = x + damped * std::clamp(params.echoFeedback, 0.0f, 0.85f);
            l += damped * params.echoMix * 0.70f;
            r += damped * params.echoMix * 0.70f;
        } else {
            echoBuf_[static_cast<size_t>(echoWrite_)] = 0.0f;
        }
        echoWrite_ = (echoWrite_ + 1) % static_cast<int>(echoBuf_.size());

        // 6. Stereo Ping-Pong Delay
        if (params.delayMix > 0.005f) {
            const float dL = readFrac(delayBufL_, delayWrite_, delaySamplesL);
            const float dR = readFrac(delayBufR_, delayWrite_, delaySamplesR);
            const float fb = std::clamp(params.delayFeedback, 0.0f, 0.85f);
            const float dampL = delayDampL_.processSample(dL);
            const float dampR = delayDampR_.processSample(dR);

            delayBufL_[static_cast<size_t>(delayWrite_)] = x + dampR * fb;
            delayBufR_[static_cast<size_t>(delayWrite_)] = x * 0.7f + dampL * fb;

            l += dampL * params.delayMix * 0.65f;
            r += dampR * params.delayMix * 0.65f;
        } else {
            delayBufL_[static_cast<size_t>(delayWrite_)] = 0.0f;
            delayBufR_[static_cast<size_t>(delayWrite_)] = 0.0f;
        }
        delayWrite_ = (delayWrite_ + 1) % static_cast<int>(delayBufL_.size());

        // 7. Stereo Reverb (Studio / Hall / Karaoke)
        if (params.reverbMix > 0.005f) {
            revPreDelay_[static_cast<size_t>(revPreWrite_)] = (l + r) * 0.5f;
            const float revIn = readFrac(revPreDelay_, revPreWrite_, preDelaySamples) * 0.14f;
            revPreWrite_ = (revPreWrite_ + 1) % static_cast<int>(revPreDelay_.size());

            float outL = 0.0f;
            float outR = 0.0f;

            for (int c = 0; c < kNumCombs; ++c) {
                const size_t cs = static_cast<size_t>(c);
                auto& bufL = combL_[cs];
                auto& bufR = combR_[cs];
                int idxL = combIdxL_[cs];
                int idxR = combIdxR_[cs];

                const float yL = bufL[static_cast<size_t>(idxL)];
                const float yR = bufR[static_cast<size_t>(idxR)];

                combFilterStateL_[cs] = flushDenormal(yL * (1.0f - damp) + combFilterStateL_[cs] * damp);
                combFilterStateR_[cs] = flushDenormal(yR * (1.0f - damp) + combFilterStateR_[cs] * damp);

                bufL[static_cast<size_t>(idxL)] = flushDenormal(revIn + combFilterStateL_[cs] * feedbackRoom);
                bufR[static_cast<size_t>(idxR)] = flushDenormal(revIn + combFilterStateR_[cs] * feedbackRoom);

                combIdxL_[cs] = (idxL + 1) % static_cast<int>(bufL.size());
                combIdxR_[cs] = (idxR + 1) % static_cast<int>(bufR.size());

                outL += yL;
                outR += yR;
            }

            // 4 series allpass diffusers
            for (int a = 0; a < kNumAllpass; ++a) {
                const size_t as = static_cast<size_t>(a);
                auto& bufL = apL_[as];
                auto& bufR = apR_[as];
                int idxL = apIdxL_[as];
                int idxR = apIdxR_[as];

                const float bOutL = bufL[static_cast<size_t>(idxL)];
                const float bOutR = bufR[static_cast<size_t>(idxR)];

                const float newOutL = -outL + bOutL;
                const float newOutR = -outR + bOutR;

                bufL[static_cast<size_t>(idxL)] = flushDenormal(outL + bOutL * 0.5f);
                bufR[static_cast<size_t>(idxR)] = flushDenormal(outR + bOutR * 0.5f);

                apIdxL_[as] = (idxL + 1) % static_cast<int>(bufL.size());
                apIdxR_[as] = (idxR + 1) % static_cast<int>(bufR.size());

                outL = newOutL;
                outR = newOutR;
            }

            const float wet = params.reverbMix * 0.85f;
            const float dry = 1.0f - params.reverbMix * 0.25f;
            l = l * dry + outL * wet;
            r = r * dry + outR * wet;
        }

        leftOut[i] = l;
        rightOut[i] = r;
    }
}

} // namespace pita::dsp
