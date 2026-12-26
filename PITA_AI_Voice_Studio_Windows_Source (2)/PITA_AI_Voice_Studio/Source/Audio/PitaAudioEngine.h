#pragma once
#include "../DSP/PitaDspEngine.h"
#include "MultiTrackModel.h"
#include "VstHostManager.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <mutex>
#include <vector>

namespace pita::audio {

enum class EngineTransportMode {
    LiveMonitor = 0,     // Hát live qua micro + nhạc nền
    StudioPlayback       // Nghe lại dự án nhiều track đã thu
};

class PitaAudioEngine : public juce::AudioIODeviceCallback {
public:
    PitaAudioEngine();
    ~PitaAudioEngine() override;

    bool initializeAudio(juce::String& outWarning);
    bool autoDetectAndConnectSoundCard(juce::String& outStatusMessage);
    juce::String getActiveAudioRouteSummary() const;
    void shutdownAudio();

    juce::AudioDeviceManager& getDeviceManager() noexcept { return deviceManager_; }
    VstHostManager& getVstManager() noexcept { return vstManager_; }

    // Parameters (thread-safe copy to audio thread)
    void setParams(const pita::dsp::StudioDspParams& newParams);
    pita::dsp::StudioDspParams getParams() const;

    // Backing track control (MP3, WAV)
    bool loadBackingTrack(const juce::File& file, juce::String& outError);
    void setBackingPlaying(bool shouldPlay);
    bool isBackingPlaying() const noexcept { return backingPlaying_.load(); }
    void setBackingPositionSeconds(double sec);
    double getBackingPositionSeconds() const noexcept;
    double getBackingLengthSeconds() const noexcept;
    juce::String getBackingTrackName() const;

    // Recording (Live + Multi-Track Studio)
    void startRecording(int targetVocalTrackIndex = 0);
    void stopRecordingAndCommit();
    bool isRecording() const noexcept { return recording_.load(); }
    double getRecordingDurationSeconds() const noexcept;

    // Studio Multi-Track Playback
    void setTransportMode(EngineTransportMode mode);
    EngineTransportMode getTransportMode() const noexcept { return transportMode_.load(); }
    void setStudioPlaying(bool shouldPlay);
    bool isStudioPlaying() const noexcept { return studioPlaying_.load(); }
    void setStudioPlayheadSeconds(double sec);
    double getStudioPlayheadSeconds() const noexcept;

    MultiTrackSession& getSession() noexcept { return session_; }
    const MultiTrackSession& getSession() const noexcept { return session_; }
    std::mutex& getSessionMutex() noexcept { return sessionMutex_; }

    // Real-time Telemetry & 3D Waveform Ring Snapshot
    pita::dsp::DspTelemetry getTelemetry() const;
    void getVisualWaveform(std::array<float, 256>& outSamples) const;
    double getCurrentSampleRate() const noexcept { return currentSampleRate_.load(); }
    int getCurrentBufferSize() const noexcept { return currentBufferSize_.load(); }
    double getEstimatedLatencyMs() const noexcept;
    juce::String getLastDeviceError() const;

    // juce::AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;
    void audioDeviceError(const juce::String& errorMessage) override;

private:
    juce::AudioDeviceManager deviceManager_;
    juce::AudioFormatManager formatManager_;
    VstHostManager vstManager_;

    pita::dsp::PitaDspEngine dspEngine_;

    mutable std::mutex paramMutex_;
    pita::dsp::StudioDspParams activeParams_;

    // Backing track in memory (resampled/ready stereo buffer for glitch-free live playback)
    mutable std::mutex backingMutex_;
    juce::AudioBuffer<float> backingBuffer_;
    juce::String backingName_;
    std::atomic<int64_t> backingSamplePos_{0};
    std::atomic<bool> backingPlaying_{false};

    // Multi-track session & live recording capture
    mutable std::mutex sessionMutex_;
    MultiTrackSession session_;
    std::vector<float> recordDryMono_;
    std::vector<float> recordMusicL_;
    std::vector<float> recordMusicR_;
    int recordTargetTrack_ = 0;
    std::atomic<bool> recording_{false};
    std::atomic<int64_t> recordedSamples_{0};

    // Studio playback pre-rendered cache
    std::atomic<EngineTransportMode> transportMode_{EngineTransportMode::LiveMonitor};
    std::atomic<bool> studioPlaying_{false};
    std::atomic<int64_t> studioPlayhead_{0};
    std::vector<float> studioMixL_, studioMixR_;

    // Pre-allocated audio-thread work buffers
    juce::AudioBuffer<float> vstWorkBuffer_;
    std::vector<float> tmpMicMono_, tmpMixL_, tmpMixR_, tmpVocL_, tmpVocR_, tmpMusicL_, tmpMusicR_;

    // Telemetry & 3D Visuals
    mutable std::mutex telemetryMutex_;
    pita::dsp::DspTelemetry lastTelemetry_;
    std::array<float, 256> visualSamples_{};
    int visualWriteIdx_ = 0;

    std::atomic<double> currentSampleRate_{48000.0};
    std::atomic<int> currentBufferSize_{256};
    mutable std::mutex errorMutex_;
    juce::String lastDeviceError_;
};

} // namespace pita::audio
