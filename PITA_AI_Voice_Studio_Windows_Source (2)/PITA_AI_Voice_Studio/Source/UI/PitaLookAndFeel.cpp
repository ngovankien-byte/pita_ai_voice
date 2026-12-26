#include "PitaLookAndFeel.h"
#include <cmath>

namespace pita::ui {

PitaLookAndFeel::PitaLookAndFeel() {
    applyTheme(PitaTheme::dark());
}

void PitaLookAndFeel::applyTheme(const PitaTheme& theme) {
    theme_ = theme;
    setColour(juce::ResizableWindow::backgroundColourId, theme.bgRoot);
    setColour(juce::Label::textColourId, theme.textPrimary);
    setColour(juce::TextButton::buttonColourId, theme.bgInput);
    setColour(juce::TextButton::textColourOffId, theme.textPrimary);
    setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    setColour(juce::ComboBox::backgroundColourId, theme.bgInput);
    setColour(juce::ComboBox::textColourId, theme.textPrimary);
    setColour(juce::ComboBox::outlineColourId, theme.borderSubtle);
    setColour(juce::PopupMenu::backgroundColourId, theme.bgCard);
    setColour(juce::PopupMenu::textColourId, theme.textPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, theme.neonPurple);
    setColour(juce::Slider::textBoxTextColourId, theme.textPrimary);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::TabbedComponent::backgroundColourId, theme.bgRoot);
    setColour(juce::TabbedButtonBar::tabOutlineColourId, theme.borderSubtle);
    setColour(juce::ListBox::backgroundColourId, theme.bgInput);
    setColour(juce::ListBox::textColourId, theme.textPrimary);
}

void PitaLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPosProportional, float rotaryStartAngle,
                                       float rotaryEndAngle, juce::Slider&) {
    const float radius = static_cast<float>(juce::jmin(width, height)) * 0.5f - 5.0f;
    if (radius <= 4.0f) return;

    const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // Track arc
    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(theme_.borderSubtle);
    g.strokePath(bgArc, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active neon gradient arc
    juce::Path valArc;
    valArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
    juce::ColourGradient grad(theme_.neonPurple, cx - radius, cy,
                              theme_.electricBlue, cx + radius, cy, false);
    g.setGradientFill(grad);
    g.strokePath(valArc, juce::PathStrokeType(4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Inner knob cap
    const float innerR = radius * 0.72f;
    g.setColour(theme_.bgCard);
    g.fillEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f);
    g.setColour(theme_.borderSubtle);
    g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 1.2f);

    // Pointer indicator
    juce::Path pointer;
    const float pLen = innerR * 0.72f;
    pointer.addRoundedRectangle(-1.6f, -innerR + 2.0f, 3.2f, pLen * 0.55f, 1.5f);
    pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
    g.setColour(theme_.electricBlue);
    g.fillPath(pointer);
}

void PitaLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float, float,
                                       juce::Slider::SliderStyle style, juce::Slider&) {
    if (style == juce::Slider::LinearVertical) {
        const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const float trackW = 6.0f;
        g.setColour(theme_.borderSubtle);
        g.fillRoundedRectangle(cx - trackW * 0.5f, static_cast<float>(y), trackW, static_cast<float>(height), 3.0f);

        const float fillTop = sliderPos;
        const float fillH = static_cast<float>(y + height) - fillTop;
        if (fillH > 0.0f) {
            juce::ColourGradient grad(theme_.electricBlue, cx, static_cast<float>(y),
                                      theme_.neonPurple, cx, static_cast<float>(y + height), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(cx - trackW * 0.5f, fillTop, trackW, fillH, 3.0f);
        }

        g.setColour(juce::Colours::white);
        g.fillRoundedRectangle(cx - 10.0f, sliderPos - 5.0f, 20.0f, 10.0f, 4.0f);
        g.setColour(theme_.neonPurple);
        g.drawRoundedRectangle(cx - 10.0f, sliderPos - 5.0f, 20.0f, 10.0f, 4.0f, 1.5f);
    } else {
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float trackH = 5.0f;
        g.setColour(theme_.borderSubtle);
        g.fillRoundedRectangle(static_cast<float>(x), cy - trackH * 0.5f, static_cast<float>(width), trackH, 2.5f);

        const float fillW = juce::jmax(0.0f, sliderPos - static_cast<float>(x));
        juce::ColourGradient grad(theme_.neonPurple, static_cast<float>(x), cy,
                                  theme_.electricBlue, static_cast<float>(x + width), cy, false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(static_cast<float>(x), cy - trackH * 0.5f, fillW, trackH, 2.5f);

        g.setColour(theme_.electricBlue);
        g.fillEllipse(sliderPos - 6.5f, cy - 6.5f, 13.0f, 13.0f);
        g.setColour(juce::Colours::white);
        g.drawEllipse(sliderPos - 6.5f, cy - 6.5f, 13.0f, 13.0f, 1.4f);
    }
}

void PitaLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                           const juce::Colour& backgroundColour,
                                           bool shouldDrawButtonAsHighlighted,
                                           bool shouldDrawButtonAsDown) {
    auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
    auto base = backgroundColour;

    if (button.getToggleState()) {
        juce::ColourGradient grad(theme_.neonPurple, bounds.getX(), bounds.getY(),
                                  theme_.electricBlue.withAlpha(0.85f), bounds.getRight(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 7.0f);
        g.setColour(theme_.electricBlue);
        g.drawRoundedRectangle(bounds, 7.0f, 1.3f);
        return;
    }

    if (shouldDrawButtonAsDown) base = base.brighter(0.22f);
    else if (shouldDrawButtonAsHighlighted) base = base.brighter(0.12f);

    g.setColour(base);
    g.fillRoundedRectangle(bounds, 7.0f);
    g.setColour(shouldDrawButtonAsHighlighted ? theme_.electricBlue : theme_.borderSubtle);
    g.drawRoundedRectangle(bounds, 7.0f, 1.1f);
}

void PitaLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                                       bool shouldDrawButtonAsHighlighted, bool) {
    auto bounds = button.getLocalBounds().toFloat();
    const float swW = 38.0f;
    const float swH = 20.0f;
    juce::Rectangle<float> swRect(bounds.getX() + 2.0f, bounds.getCentreY() - swH * 0.5f, swW, swH);

    const bool on = button.getToggleState();
    if (on) {
        juce::ColourGradient grad(theme_.neonPurple, swRect.getX(), swRect.getY(),
                                  theme_.electricBlue, swRect.getRight(), swRect.getY(), false);
        g.setGradientFill(grad);
    } else {
        g.setColour(theme_.bgInput);
    }
    g.fillRoundedRectangle(swRect, swH * 0.5f);
    g.setColour(shouldDrawButtonAsHighlighted ? theme_.electricBlue : theme_.borderSubtle);
    g.drawRoundedRectangle(swRect, swH * 0.5f, 1.1f);

    const float knobX = on ? (swRect.getRight() - swH + 2.0f) : (swRect.getX() + 2.0f);
    g.setColour(juce::Colours::white);
    g.fillEllipse(knobX, swRect.getY() + 2.0f, swH - 4.0f, swH - 4.0f);

    g.setColour(theme_.textPrimary);
    g.setFont(juce::FontOptions(13.5f));
    g.drawText(button.getButtonText(),
               bounds.withLeft(swRect.getRight() + 8.0f),
               juce::Justification::centredLeft, true);
}

void PitaLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool,
                                   int, int, int, int, juce::ComboBox&) {
    auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(1.0f);
    g.setColour(theme_.bgInput);
    g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(theme_.borderSubtle);
    g.drawRoundedRectangle(bounds, 6.0f, 1.1f);

    // Neon dropdown chevron
    juce::Path arrow;
    const float ax = static_cast<float>(width) - 18.0f;
    const float ay = static_cast<float>(height) * 0.5f - 2.5f;
    arrow.startNewSubPath(ax, ay);
    arrow.lineTo(ax + 5.0f, ay + 5.0f);
    arrow.lineTo(ax + 10.0f, ay);
    g.setColour(theme_.electricBlue);
    g.strokePath(arrow, juce::PathStrokeType(1.8f));
}

void PitaLookAndFeel::drawPitaLogo(juce::Graphics& g, juce::Rectangle<float> bounds, const PitaTheme& theme) {
    // Emblem badge on left
    const float badgeSize = juce::jmin(bounds.getHeight() - 4.0f, 40.0f);
    juce::Rectangle<float> badge(bounds.getX(), bounds.getCentreY() - badgeSize * 0.5f, badgeSize, badgeSize);

    juce::ColourGradient grad(theme.neonPurple, badge.getX(), badge.getY(),
                              theme.electricBlue, badge.getRight(), badge.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(badge, 10.0f);

    // Stylized soundwave "P" waveform inside badge
    g.setColour(juce::Colours::white);
    const float midY = badge.getCentreY();
    const float bx = badge.getX();
    const float bw = badge.getWidth();
    const float heights[5] = {0.28f, 0.62f, 0.78f, 0.48f, 0.30f};
    for (int i = 0; i < 5; ++i) {
        const float barH = badgeSize * heights[i];
        const float barX = bx + bw * (0.18f + static_cast<float>(i) * 0.15f);
        g.fillRoundedRectangle(barX, midY - barH * 0.5f, 3.2f, barH, 1.6f);
    }

    // Brand typography
    auto textRect = bounds.withLeft(badge.getRight() + 12.0f);
    g.setColour(theme.textPrimary);
    g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
    g.drawText("PITA AI VOICE STUDIO", textRect.removeFromTop(textRect.getHeight() * 0.58f),
               juce::Justification::bottomLeft, false);

    g.setColour(theme.electricBlue);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("PHÒNG THU AI CHUYÊN NGHIỆP  •  REAL-TIME AUTOTUNE & DSP",
               textRect, juce::Justification::topLeft, false);
}

} // namespace pita::ui
