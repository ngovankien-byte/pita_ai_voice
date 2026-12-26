#include "Waveform3DComponent.h"
#include "../DSP/YinPitchDetector.h"
#include <cmath>

namespace pita::ui {

Waveform3DComponent::Waveform3DComponent(pita::audio::PitaAudioEngine& engine)
    : engine_(engine) {
    for (int i = 0; i < kDepthLayers; ++i) {
        std::array<float, kPointsPerLayer> row{};
        row.fill(0.0f);
        historyLayers_.push_back(row);
    }
    startTimerHz(60);
}

Waveform3DComponent::~Waveform3DComponent() {
    stopTimer();
}

void Waveform3DComponent::setTheme(const PitaTheme& theme) {
    theme_ = theme;
    repaint();
}

void Waveform3DComponent::timerCallback() {
    std::array<float, 256> raw{};
    engine_.getVisualWaveform(raw);
    telemetry_ = engine_.getTelemetry();
    phase_ += 0.045f;

    std::array<float, kPointsPerLayer> downsampled{};
    for (int i = 0; i < kPointsPerLayer; ++i) {
        const float v = raw[static_cast<size_t>(i * 4)];
        // Add subtle ambient breathing wave when idle so 3D surface stays alive
        const float idle = 0.015f * std::sin(phase_ + static_cast<float>(i) * 0.22f);
        downsampled[static_cast<size_t>(i)] = v + idle;
    }

    historyLayers_.pop_back();
    historyLayers_.push_front(downsampled);
    repaint();
}

void Waveform3DComponent::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat();
    g.setColour(theme_.bgPanel);
    g.fillRoundedRectangle(bounds, 12.0f);
    g.setColour(theme_.borderSubtle);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, 1.2f);

    const float w = bounds.getWidth();
    const float h = bounds.getHeight();
    const float cx = bounds.getCentreX();
    const float baseCy = bounds.getY() + h * 0.60f;

    // Perspective 3D studio floor grid
    g.setColour(theme_.neonPurple.withAlpha(theme_.isDark ? 0.14f : 0.08f));
    for (int r = 0; r < 6; ++r) {
        const float t = static_cast<float>(r) / 5.0f;
        const float y = bounds.getBottom() - 8.0f - t * (h * 0.42f);
        g.drawLine(bounds.getX() + 14.0f, y, bounds.getRight() - 14.0f, y, 1.0f);
    }
    for (int c = -5; c <= 5; ++c) {
        const float xBottom = cx + static_cast<float>(c) * (w * 0.11f);
        const float xTop = cx + static_cast<float>(c) * (w * 0.052f);
        g.drawLine(xBottom, bounds.getBottom() - 8.0f, xTop, bounds.getY() + h * 0.22f, 1.0f);
    }

    // 3D Layered Perspective Waveform Ribbons (back to front)
    for (int layer = kDepthLayers - 1; layer >= 0; --layer) {
        const float depthT = static_cast<float>(layer) / static_cast<float>(kDepthLayers - 1);
        const float scaleX = 1.0f / (1.0f + depthT * 0.55f);
        const float yOffset = -depthT * (h * 0.28f);
        const float ampScale = (1.0f - depthT * 0.45f) * (h * 0.42f);

        const auto& pts = historyLayers_[static_cast<size_t>(layer)];
        juce::Path wavePath;

        for (int i = 0; i < kPointsPerLayer; ++i) {
            const float nx = (static_cast<float>(i) / static_cast<float>(kPointsPerLayer - 1)) - 0.5f;
            const float px = cx + nx * (w * 0.90f) * scaleX;
            const float py = baseCy + yOffset - pts[static_cast<size_t>(i)] * ampScale;

            if (i == 0) wavePath.startNewSubPath(px, py);
            else wavePath.lineTo(px, py);
        }

        const float alpha = (1.0f - depthT * 0.78f);
        const juce::Colour lineCol = theme_.neonPurple.interpolatedWith(theme_.electricBlue, 1.0f - depthT);
        g.setColour(lineCol.withAlpha(alpha));
        g.strokePath(wavePath, juce::PathStrokeType(layer == 0 ? 2.8f : 1.5f,
                                                    juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));
    }

    // HUD Badges: Live AutoTune Pitch & Latency
    const int detectedMidiInt = static_cast<int>(std::round(telemetry_.detectedMidiNote));
    const int targetMidiInt = static_cast<int>(std::round(telemetry_.targetMidiNote));
    const juce::String noteStr = telemetry_.voiced
        ? (juce::String(pita::dsp::YinPitchDetector::midiNoteName(detectedMidiInt))
           + " -> " + juce::String(pita::dsp::YinPitchDetector::midiNoteName(targetMidiInt))
           + " (" + juce::String(telemetry_.pitchCorrectionCents >= 0 ? "+" : "")
           + juce::String(static_cast<int>(telemetry_.pitchCorrectionCents)) + " ct)")
        : "Đang chờ giọng hát...";

    g.setColour(theme_.bgCard.withAlpha(0.84f));
    g.fillRoundedRectangle(bounds.getX() + 12.0f, bounds.getY() + 10.0f, 250.0f, 28.0f, 6.0f);
    g.setColour(theme_.electricBlue);
    g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    g.drawText("AI Pitch: " + noteStr,
               static_cast<int>(bounds.getX() + 20.0f), static_cast<int>(bounds.getY() + 10.0f),
               236, 28, juce::Justification::centredLeft, true);

    const juce::String statStr = "Độ trễ: " + juce::String(engine_.getEstimatedLatencyMs(), 1)
        + " ms  |  CPU DSP: " + juce::String(telemetry_.cpuLoadPercent, 1) + "%";
    g.setColour(theme_.bgCard.withAlpha(0.84f));
    g.fillRoundedRectangle(bounds.getRight() - 255.0f, bounds.getY() + 10.0f, 243.0f, 28.0f, 6.0f);
    g.setColour(theme_.textPrimary);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText(statStr,
               static_cast<int>(bounds.getRight() - 248.0f), static_cast<int>(bounds.getY() + 10.0f),
               230, 28, juce::Justification::centredRight, true);
}

} // namespace pita::ui
