#pragma once
#include "../DSP/DspTypes.h"
#include "../DSP/PitaDspEngine.h"
#include <string>
#include <vector>

namespace pita::audio {

struct AudioClip {
    int id = 0;
    std::string name;
    int64_t startSample = 0;       // Position on timeline
    int64_t sourceOffset = 0;      // Offset inside sourceAudio
    int64_t lengthSamples = 0;     // Visible/playable length
    float gainDb = 0.0f;

    // Non-destructive per-clip DSP override (chỉnh sửa từng đoạn giọng hát & áp dụng hiệu ứng sau khi thu)
    bool hasCustomParams = false;
    pita::dsp::StudioDspParams customParams;

    // Source audio: 1 channel (mono dry vocal) or 2 channels (stereo backing/processed)
    std::vector<std::vector<float>> sourceAudio;

    int64_t endSample() const noexcept { return startSample + lengthSamples; }
};

struct StudioTrack {
    int id = 0;
    std::string name;
    bool isVocalTrack = true;
    bool isBackingTrack = false;
    bool armed = false;
    bool muted = false;
    bool solo = false;
    float volumeDb = 0.0f;
    float pan = 0.0f; // -1 .. +1
    std::vector<AudioClip> clips;
};

class MultiTrackSession {
public:
    MultiTrackSession();

    void clear(int sampleRate = 48000);
    int getSampleRate() const noexcept { return sampleRate_; }
    void setSampleRate(int sr) noexcept { sampleRate_ = sr; }

    int addTrack(const std::string& name, bool isVocalTrack, bool isBackingTrack = false);
    std::vector<StudioTrack>& getTracks() noexcept { return tracks_; }
    const std::vector<StudioTrack>& getTracks() const noexcept { return tracks_; }

    int addClipToTrack(int trackIndex,
                       const std::string& clipName,
                       int64_t startSample,
                       std::vector<std::vector<float>> audioData);

    // Non-destructive timeline editing: Cut/Split, Delete, Trim, Move, Set Clip FX
    bool splitClipAtSample(int trackIndex, int clipIndex, int64_t splitTimelineSample);
    bool deleteClip(int trackIndex, int clipIndex);
    bool trimClip(int trackIndex, int clipIndex, int64_t newStartSample, int64_t newLengthSamples);
    bool moveClip(int trackIndex, int clipIndex, int64_t newStartSample);
    bool spliceClips(int trackIndex, int firstClipIndex, int secondClipIndex);
    bool setClipCustomParams(int trackIndex, int clipIndex, const pita::dsp::StudioDspParams& params);

    int64_t getTotalLengthSamples() const noexcept;

    // Render full timeline or playback slice (used for studio playback preview & export)
    void renderRange(int64_t startSample,
                     int numSamples,
                     const pita::dsp::StudioDspParams& globalParams,
                     bool includeVocalTracks,
                     bool includeBackingTracks,
                     bool applyVocalDsp,
                     std::vector<float>& outL,
                     std::vector<float>& outR) const;

private:
    int sampleRate_ = 48000;
    int nextTrackId_ = 1;
    int nextClipId_ = 1;
    std::vector<StudioTrack> tracks_;
};

} // namespace pita::audio
