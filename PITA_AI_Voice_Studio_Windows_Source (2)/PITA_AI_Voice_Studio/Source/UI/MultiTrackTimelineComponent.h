#pragma once
#include "Theme.h"
#include "../Audio/PitaAudioEngine.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace pita::ui {

class MultiTrackTimelineComponent : public juce::Component, private juce::Timer {
public:
    explicit MultiTrackTimelineComponent(pita::audio::PitaAudioEngine& engine);
    ~MultiTrackTimelineComponent() override;

    void setTheme(const PitaTheme& theme);

    int getSelectedTrack() const noexcept { return selectedTrack_; }
    int getSelectedClip() const noexcept { return selectedClip_; }
    double getPlayheadSeconds() const noexcept { return playheadSeconds_; }

    std::function<void(int trackIdx, int clipIdx)> onClipSelected;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;

private:
    void timerCallback() override;

    pita::audio::PitaAudioEngine& engine_;
    PitaTheme theme_ = PitaTheme::dark();

    int selectedTrack_ = 0;
    int selectedClip_ = -1;
    double playheadSeconds_ = 0.0;
    double pixelsPerSecond_ = 85.0;
    int headerWidth_ = 190;
    bool draggingClip_ = false;
    int64_t dragStartSampleOffset_ = 0;
};

} // namespace pita::ui
