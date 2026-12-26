#pragma once
#include "DspTypes.h"
#include "BiquadFilter.h"
#include <array>
#include <vector>

namespace pita::dsp {

class VocalEffects {
public:
    void prepare(double sampleRate);
    void reset() noexcept;

    // Takes processed mono vocal and outputs stereo vocal (leftOut, rightOut)
    void process(const float* monoInput, float* leftOut, float* rightOut,
                 int numSamples, const VocalEffectsParams& params) noexcept;

private:
    void updateToneMacros(const VocalEffectsParams& params) noexcept;

    double sampleRate_ = 48000.0;

    // Tone Macros
    BiquadFilter bassFilter_;
    BiquadFilter trebleFilter_;
    BiquadFilter warmFilter_;
    BiquadFilter brightPresFilter_;
    BiquadFilter brightAirFilter_;
    BiquadFilter deepChestFilter_;
    BiquadFilter deepSubLp_;
    float lastBass_ = -99.0f;
    float lastTreble_ = -99.0f;
    float lastWarm_ = -99.0f;
    float lastBright_ = -99.0f;
    float lastDeep_ = -99.0f;
    float subFlipFlop_ = 1.0f;
    float prevSign_ = 1.0f;

    // Echo
    std::vector<float> echoBuf_;
    int echoWrite_ = 0;
    BiquadFilter echoDamp_;

    // Stereo Delay (Ping-Pong)
    std::vector<float> delayBufL_;
    std::vector<float> delayBufR_;
    int delayWrite_ = 0;
    BiquadFilter delayDampL_, delayDampR_;

    // Chorus + Flanger + Doubler shared delay lines
    std::vector<float> modBufL_;
    std::vector<float> modBufR_;
    int modWrite_ = 0;
    float chorusLfoPhase_ = 0.0f;
    float flangerLfoPhase_ = 0.0f;
    float flangerPrevL_ = 0.0f;
    float flangerPrevR_ = 0.0f;

    // Stereo Moorer/FDN Reverb (8 parallel comb filters + 4 series allpass per channel + pre-delay)
    static constexpr int kNumCombs = 8;
    static constexpr int kNumAllpass = 4;
    std::vector<float> revPreDelay_;
    int revPreWrite_ = 0;

    std::array<std::vector<float>, kNumCombs> combL_, combR_;
    std::array<int, kNumCombs> combIdxL_{}, combIdxR_{};
    std::array<float, kNumCombs> combFilterStateL_{}, combFilterStateR_{};

    std::array<std::vector<float>, kNumAllpass> apL_, apR_;
    std::array<int, kNumAllpass> apIdxL_{}, apIdxR_{};
};

} // namespace pita::dsp
