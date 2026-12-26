#pragma once
#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace pita::ui {

class PitaLookAndFeel : public juce::LookAndFeel_V4 {
public:
    PitaLookAndFeel();

    void applyTheme(const PitaTheme& theme);
    const PitaTheme& getTheme() const noexcept { return theme_; }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override;

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

    static void drawPitaLogo(juce::Graphics& g, juce::Rectangle<float> bounds, const PitaTheme& theme);

private:
    PitaTheme theme_ = PitaTheme::dark();
};

} // namespace pita::ui
