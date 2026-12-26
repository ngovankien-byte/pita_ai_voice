#include "MultiTrackTimelineComponent.h"
#include <algorithm>
#include <cmath>

namespace pita::ui {

MultiTrackTimelineComponent::MultiTrackTimelineComponent(pita::audio::PitaAudioEngine& engine)
    : engine_(engine) {
    startTimerHz(30);
}

MultiTrackTimelineComponent::~MultiTrackTimelineComponent() {
    stopTimer();
}

void MultiTrackTimelineComponent::setTheme(const PitaTheme& theme) {
    theme_ = theme;
    repaint();
}

void MultiTrackTimelineComponent::timerCallback() {
    if (engine_.isStudioPlaying()) {
        playheadSeconds_ = engine_.getStudioPlayheadSeconds();
    }
    repaint();
}

void MultiTrackTimelineComponent::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat();
    g.setColour(theme_.bgPanel);
    g.fillRoundedRectangle(bounds, 10.0f);
    g.setColour(theme_.borderSubtle);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.2f);

    const float rulerH = 26.0f;
    // Time ruler
    g.setColour(theme_.bgCard);
    g.fillRect(bounds.getX() + headerWidth_, bounds.getY(), bounds.getWidth() - headerWidth_, rulerH);
    g.setColour(theme_.textSecondary);
    g.setFont(juce::FontOptions(11.0f));
    const int maxSec = static_cast<int>((bounds.getWidth() - headerWidth_) / pixelsPerSecond_) + 1;
    for (int s = 0; s <= maxSec; ++s) {
        const float x = bounds.getX() + static_cast<float>(headerWidth_) + static_cast<float>(s * pixelsPerSecond_);
        g.drawLine(x, bounds.getY() + 14.0f, x, bounds.getY() + rulerH, 1.0f);
        g.drawText(juce::String(s) + "s", static_cast<int>(x + 3), static_cast<int>(bounds.getY() + 2), 30, 14,
                   juce::Justification::left, false);
    }

    std::lock_guard<std::mutex> lock(engine_.getSessionMutex());
    const auto& session = engine_.getSession();
    const auto& tracks = session.getTracks();
    const double sr = std::max(8000.0, static_cast<double>(session.getSampleRate()));
    const float trackH = tracks.empty() ? 80.0f : std::max(64.0f, (bounds.getHeight() - rulerH) / static_cast<float>(tracks.size()));

    for (size_t ti = 0; ti < tracks.size(); ++ti) {
        const auto& tr = tracks[ti];
        const float ty = bounds.getY() + rulerH + static_cast<float>(ti) * trackH;

        // Track header
        juce::Rectangle<float> hdr(bounds.getX() + 4.0f, ty + 4.0f, static_cast<float>(headerWidth_ - 8), trackH - 8.0f);
        g.setColour(static_cast<int>(ti) == selectedTrack_ ? theme_.bgInput : theme_.bgCard);
        g.fillRoundedRectangle(hdr, 6.0f);
        g.setColour(tr.armed ? theme_.neonPink : theme_.borderSubtle);
        g.drawRoundedRectangle(hdr, 6.0f, tr.armed ? 1.5f : 1.0f);

        g.setColour(theme_.textPrimary);
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        g.drawText(tr.name, hdr.reduced(8.0f, 6.0f).removeFromTop(20.0f), juce::Justification::centredLeft, true);

        juce::String badge = tr.muted ? "[MUTE] " : "";
        if (tr.solo) badge += "[SOLO] ";
        if (tr.armed) badge += "[ARM REC]";
        g.setColour(tr.muted ? theme_.meterRed : (tr.armed ? theme_.neonPink : theme_.textSecondary));
        g.setFont(juce::FontOptions(11.0f));
        g.drawText(badge.isEmpty() ? (tr.isVocalTrack ? "Track Giọng Hát" : "Track Nhạc Nền") : badge,
                   hdr.reduced(8.0f, 6.0f).removeFromBottom(18.0f), juce::Justification::centredLeft, true);

        // Lane background
        g.setColour(theme_.borderSubtle.withAlpha(0.35f));
        g.drawLine(bounds.getX() + headerWidth_, ty + trackH, bounds.getRight(), ty + trackH, 1.0f);

        // Clips + real min/max waveform
        for (size_t ci = 0; ci < tr.clips.size(); ++ci) {
            const auto& cl = tr.clips[ci];
            const float cx = bounds.getX() + static_cast<float>(headerWidth_) +
                             static_cast<float>((static_cast<double>(cl.startSample) / sr) * pixelsPerSecond_);
            const float cw = std::max(14.0f,
                             static_cast<float>((static_cast<double>(cl.lengthSamples) / sr) * pixelsPerSecond_));
            juce::Rectangle<float> clipRect(cx, ty + 6.0f, cw, trackH - 12.0f);

            const bool isSel = (static_cast<int>(ti) == selectedTrack_ && static_cast<int>(ci) == selectedClip_);
            const juce::Colour baseCol = tr.isVocalTrack ? theme_.neonPurple : theme_.electricBlue;
            g.setColour(baseCol.withAlpha(isSel ? 0.36f : 0.20f));
            g.fillRoundedRectangle(clipRect, 6.0f);
            g.setColour(isSel ? theme_.electricBlue : baseCol);
            g.drawRoundedRectangle(clipRect, 6.0f, isSel ? 2.0f : 1.1f);

            // Draw real audio waveform peaks
            if (!cl.sourceAudio.empty() && !cl.sourceAudio[0].empty()) {
                const auto& ch0 = cl.sourceAudio[0];
                const int pixW = static_cast<int>(clipRect.getWidth()) - 4;
                const float midY = clipRect.getCentreY();
                const float halfH = clipRect.getHeight() * 0.36f;
                g.setColour(isSel ? juce::Colours::white : baseCol.brighter(0.35f));

                for (int px = 0; px < pixW; ++px) {
                    const double frac0 = static_cast<double>(px) / std::max(1, pixW);
                    const double frac1 = static_cast<double>(px + 1) / std::max(1, pixW);
                    const int64_t s0 = cl.sourceOffset + static_cast<int64_t>(frac0 * static_cast<double>(cl.lengthSamples));
                    const int64_t s1 = std::max(s0 + 1, cl.sourceOffset + static_cast<int64_t>(frac1 * static_cast<double>(cl.lengthSamples)));
                    float minV = 0.0f, maxV = 0.0f;
                    const int64_t step = std::max<int64_t>(1, (s1 - s0) / 8);
                    for (int64_t s = s0; s < s1 && s < static_cast<int64_t>(ch0.size()); s += step) {
                        const float v = ch0[static_cast<size_t>(s)];
                        minV = std::min(minV, v);
                        maxV = std::max(maxV, v);
                    }
                    const float xDraw = clipRect.getX() + 2.0f + static_cast<float>(px);
                    g.drawLine(xDraw, midY - maxV * halfH, xDraw, midY - minV * halfH, 1.0f);
                }
            }

            // Clip label
            juce::String clipTitle = cl.name + (cl.hasCustomParams ? " [FX Riêng]" : "");
            g.setColour(theme_.textPrimary);
            g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
            g.drawText(clipTitle, clipRect.reduced(5.0f, 2.0f).removeFromTop(15.0f),
                       juce::Justification::left, true);
        }
    }

    // Playhead vertical line
    const float phX = bounds.getX() + static_cast<float>(headerWidth_) +
                      static_cast<float>(playheadSeconds_ * pixelsPerSecond_);
    if (phX >= bounds.getX() + headerWidth_ && phX <= bounds.getRight()) {
        g.setColour(theme_.neonPink);
        g.drawLine(phX, bounds.getY(), phX, bounds.getBottom(), 2.0f);
        juce::Path tri;
        tri.addTriangle(phX - 6.0f, bounds.getY(), phX + 6.0f, bounds.getY(), phX, bounds.getY() + 10.0f);
        g.fillPath(tri);
    }
}

void MultiTrackTimelineComponent::mouseDown(const juce::MouseEvent& e) {
    draggingClip_ = false;
    const float x = static_cast<float>(e.x);
    const float y = static_cast<float>(e.y);
    const float rulerH = 26.0f;

    std::lock_guard<std::mutex> lock(engine_.getSessionMutex());
    auto& session = engine_.getSession();
    auto& tracks = session.getTracks();
    if (tracks.empty()) return;

    const float trackH = std::max(64.0f, (static_cast<float>(getHeight()) - rulerH) / static_cast<float>(tracks.size()));
    const double sr = std::max(8000.0, static_cast<double>(session.getSampleRate()));

    if (y >= rulerH && x >= headerWidth_) {
        const int ti = std::clamp(static_cast<int>((y - rulerH) / trackH), 0, static_cast<int>(tracks.size()) - 1);
        selectedTrack_ = ti;
        selectedClip_ = -1;

        const double clickSec = std::max(0.0, (x - headerWidth_) / pixelsPerSecond_);
        const int64_t clickSample = static_cast<int64_t>(clickSec * sr);

        const auto& clips = tracks[static_cast<size_t>(ti)].clips;
        for (size_t ci = 0; ci < clips.size(); ++ci) {
            if (clickSample >= clips[ci].startSample && clickSample <= clips[ci].endSample()) {
                selectedClip_ = static_cast<int>(ci);
                draggingClip_ = true;
                dragStartSampleOffset_ = clickSample - clips[ci].startSample;
                break;
            }
        }

        playheadSeconds_ = clickSec;
        engine_.setStudioPlayheadSeconds(clickSec);
        if (onClipSelected) onClipSelected(selectedTrack_, selectedClip_);
        repaint();
    } else if (x >= headerWidth_) {
        playheadSeconds_ = std::max(0.0, (x - headerWidth_) / pixelsPerSecond_);
        engine_.setStudioPlayheadSeconds(playheadSeconds_);
        repaint();
    } else if (y >= rulerH && x < headerWidth_) {
        const int ti = std::clamp(static_cast<int>((y - rulerH) / trackH), 0, static_cast<int>(tracks.size()) - 1);
        selectedTrack_ = ti;
        if (onClipSelected) onClipSelected(selectedTrack_, selectedClip_);
        repaint();
    }
}

void MultiTrackTimelineComponent::mouseDrag(const juce::MouseEvent& e) {
    if (!draggingClip_ || selectedClip_ < 0) {
        if (e.x >= headerWidth_) {
            playheadSeconds_ = std::max(0.0, (e.x - headerWidth_) / pixelsPerSecond_);
            engine_.setStudioPlayheadSeconds(playheadSeconds_);
            repaint();
        }
        return;
    }

    std::lock_guard<std::mutex> lock(engine_.getSessionMutex());
    auto& session = engine_.getSession();
    const double sr = std::max(8000.0, static_cast<double>(session.getSampleRate()));
    const double dragSec = std::max(0.0, (e.x - headerWidth_) / pixelsPerSecond_);
    const int64_t newStart = std::max<int64_t>(0, static_cast<int64_t>(dragSec * sr) - dragStartSampleOffset_);
    session.moveClip(selectedTrack_, selectedClip_, newStart);
    repaint();
}

} // namespace pita::ui
