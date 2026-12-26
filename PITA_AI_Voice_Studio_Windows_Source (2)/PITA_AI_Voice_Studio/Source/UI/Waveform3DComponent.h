#pragma once
#include "Theme.h"
#include "../Audio/PitaAudioEngine.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <deque>

namespace pita::ui {

class Waveform3DComponent : public juce::Component, private juce::Timer {
public:
    explicit Waveform3DComponent(pita::audio::PitaAudioEngine& engine);
    ~Waveform3DComponent() override;

    void setTheme(const PitaTheme& theme);
    void paint(juce::Graphics& g) override;

private:
    void timerCallback() override;

    pita::audio::PitaAudioEngine& engine_;
    PitaTheme theme_ = PitaTheme::dark();

    static constexpr int kDepthLayers = 12;
    static constexpr int kPointsPerLayer = 64;
    std::deque<std::array<float, kPointsPerLayer>> historyLayers_;
    pita::dsp::DspTelemetry telemetry_;
    float phase_ = 0.0f;
};

} // namespace pita::ui
