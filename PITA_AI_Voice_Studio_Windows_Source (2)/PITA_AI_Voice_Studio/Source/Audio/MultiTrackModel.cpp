#include "MultiTrackModel.h"
#include "../DSP/BiquadFilter.h"
#include <algorithm>
#include <cmath>

namespace pita::audio {

MultiTrackSession::MultiTrackSession() {
    clear(48000);
}

void MultiTrackSession::clear(int sampleRate) {
    sampleRate_ = std::max(8000, sampleRate);
    tracks_.clear();
    nextTrackId_ = 1;
    nextClipId_ = 1;

    // Default studio tracks: Track 1 (Giọng hát chính), Track 2 (Giọng bè / Hát đè), Track 3 (Nhạc nền Beat)
    addTrack("Track 1 - Giọng hát chính", true, false);
    tracks_[0].armed = true;
    addTrack("Track 2 - Giọng bè / Harmony", true, false);
    addTrack("Track 3 - Nhạc nền (Beat)", false, true);
}

int MultiTrackSession::addTrack(const std::string& name, bool isVocalTrack, bool isBackingTrack) {
    StudioTrack t;
    t.id = nextTrackId_++;
    t.name = name;
    t.isVocalTrack = isVocalTrack;
    t.isBackingTrack = isBackingTrack;
    tracks_.push_back(std::move(t));
    return static_cast<int>(tracks_.size()) - 1;
}

int MultiTrackSession::addClipToTrack(int trackIndex,
                                      const std::string& clipName,
                                      int64_t startSample,
                                      std::vector<std::vector<float>> audioData) {
    if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks_.size())) return -1;
    if (audioData.empty() || audioData[0].empty()) return -1;

    AudioClip clip;
    clip.id = nextClipId_++;
    clip.name = clipName;
    clip.startSample = std::max<int64_t>(0, startSample);
    clip.sourceOffset = 0;
    clip.lengthSamples = static_cast<int64_t>(audioData[0].size());
    clip.sourceAudio = std::move(audioData);

    auto& clips = tracks_[static_cast<size_t>(trackIndex)].clips;
    clips.push_back(std::move(clip));
    return static_cast<int>(clips.size()) - 1;
}

bool MultiTrackSession::splitClipAtSample(int trackIndex, int clipIndex, int64_t splitTimelineSample) {
    if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks_.size())) return false;
    auto& clips = tracks_[static_cast<size_t>(trackIndex)].clips;
    if (clipIndex < 0 || clipIndex >= static_cast<int>(clips.size())) return false;

    const AudioClip orig = clips[static_cast<size_t>(clipIndex)];
    if (splitTimelineSample <= orig.startSample + 32 || splitTimelineSample >= orig.endSample() - 32) {
        return false;
    }

    const int64_t leftLen = splitTimelineSample - orig.startSample;
    const int64_t rightLen = orig.lengthSamples - leftLen;

    AudioClip left = orig;
    left.lengthSamples = leftLen;
    left.name = orig.name + " (A)";

    AudioClip right = orig;
    right.id = nextClipId_++;
    right.name = orig.name + " (B)";
    right.startSample = splitTimelineSample;
    right.sourceOffset = orig.sourceOffset + leftLen;
    right.lengthSamples = rightLen;

    clips[static_cast<size_t>(clipIndex)] = std::move(left);
    clips.insert(clips.begin() + clipIndex + 1, std::move(right));
    return true;
}

bool MultiTrackSession::deleteClip(int trackIndex, int clipIndex) {
    if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks_.size())) return false;
    auto& clips = tracks_[static_cast<size_t>(trackIndex)].clips;
    if (clipIndex < 0 || clipIndex >= static_cast<int>(clips.size())) return false;
    clips.erase(clips.begin() + clipIndex);
    return true;
}

bool MultiTrackSession::trimClip(int trackIndex, int clipIndex, int64_t newStartSample, int64_t newLengthSamples) {
    if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks_.size())) return false;
    auto& clips = tracks_[static_cast<size_t>(trackIndex)].clips;
    if (clipIndex < 0 || clipIndex >= static_cast<int>(clips.size())) return false;

    AudioClip& c = clips[static_cast<size_t>(clipIndex)];
    if (c.sourceAudio.empty()) return false;
    const int64_t srcTotal = static_cast<int64_t>(c.sourceAudio[0].size());

    newStartSample = std::max<int64_t>(0, newStartSample);
    const int64_t deltaStart = newStartSample - c.startSample;
    const int64_t newOffset = std::clamp<int64_t>(c.sourceOffset + deltaStart, 0, std::max<int64_t>(0, srcTotal - 1));
    const int64_t maxAvail = srcTotal - newOffset;
    const int64_t clampedLen = std::clamp<int64_t>(newLengthSamples, 32, maxAvail);

    c.startSample = newStartSample;
    c.sourceOffset = newOffset;
    c.lengthSamples = clampedLen;
    return true;
}

bool MultiTrackSession::moveClip(int trackIndex, int clipIndex, int64_t newStartSample) {
    if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks_.size())) return false;
    auto& clips = tracks_[static_cast<size_t>(trackIndex)].clips;
    if (clipIndex < 0 || clipIndex >= static_cast<int>(clips.size())) return false;
    clips[static_cast<size_t>(clipIndex)].startSample = std::max<int64_t>(0, newStartSample);
    return true;
}

bool MultiTrackSession::spliceClips(int trackIndex, int firstClipIndex, int secondClipIndex) {
    if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks_.size())) return false;
    auto& clips = tracks_[static_cast<size_t>(trackIndex)].clips;
    if (firstClipIndex < 0 || firstClipIndex >= static_cast<int>(clips.size()) ||
        secondClipIndex < 0 || secondClipIndex >= static_cast<int>(clips.size()) ||
        firstClipIndex == secondClipIndex) {
        return false;
    }

    const AudioClip& a = clips[static_cast<size_t>(firstClipIndex)];
    const AudioClip& b = clips[static_cast<size_t>(secondClipIndex)];
    if (a.sourceAudio.empty() || b.sourceAudio.empty()) return false;

    const size_t numCh = std::max(a.sourceAudio.size(), b.sourceAudio.size());
    const int64_t totalLen = a.lengthSamples + b.lengthSamples;
    std::vector<std::vector<float>> merged(numCh, std::vector<float>(static_cast<size_t>(totalLen), 0.0f));

    const float gainA = pita::dsp::dbToLinear(a.gainDb);
    const float gainB = pita::dsp::dbToLinear(b.gainDb);

    for (size_t ch = 0; ch < numCh; ++ch) {
        const auto& srcA = a.sourceAudio[std::min(ch, a.sourceAudio.size() - 1)];
        const auto& srcB = b.sourceAudio[std::min(ch, b.sourceAudio.size() - 1)];

        for (int64_t i = 0; i < a.lengthSamples; ++i) {
            const int64_t sIdx = a.sourceOffset + i;
            if (sIdx >= 0 && sIdx < static_cast<int64_t>(srcA.size())) {
                merged[ch][static_cast<size_t>(i)] = srcA[static_cast<size_t>(sIdx)] * gainA;
            }
        }
        for (int64_t i = 0; i < b.lengthSamples; ++i) {
            const int64_t sIdx = b.sourceOffset + i;
            if (sIdx >= 0 && sIdx < static_cast<int64_t>(srcB.size())) {
                merged[ch][static_cast<size_t>(a.lengthSamples + i)] = srcB[static_cast<size_t>(sIdx)] * gainB;
            }
        }
    }

    // 2 ms smooth splice crossfade at join boundary
    const int64_t fadeSamples = std::min<int64_t>(96, std::min(a.lengthSamples, b.lengthSamples) / 2);
    if (fadeSamples > 2) {
        for (size_t ch = 0; ch < numCh; ++ch) {
            const int64_t join = a.lengthSamples;
            for (int64_t f = -fadeSamples; f < fadeSamples; ++f) {
                const float t = static_cast<float>(f + fadeSamples) / static_cast<float>(2 * fadeSamples);
                const size_t idx = static_cast<size_t>(join + f);
                const float smoothed = 0.5f * (merged[ch][idx] + merged[ch][std::min(merged[ch].size() - 1, idx + 1)]);
                merged[ch][idx] = merged[ch][idx] * (1.0f - 0.35f * std::sin(pita::dsp::kPi * t)) +
                                  smoothed * (0.35f * std::sin(pita::dsp::kPi * t));
            }
        }
    }

    AudioClip spliced;
    spliced.id = nextClipId_++;
    spliced.name = a.name + " + " + b.name;
    spliced.startSample = std::min(a.startSample, b.startSample);
    spliced.sourceOffset = 0;
    spliced.lengthSamples = totalLen;
    spliced.hasCustomParams = a.hasCustomParams;
    spliced.customParams = a.customParams;
    spliced.sourceAudio = std::move(merged);

    const int hi = std::max(firstClipIndex, secondClipIndex);
    const int lo = std::min(firstClipIndex, secondClipIndex);
    clips.erase(clips.begin() + hi);
    clips[static_cast<size_t>(lo)] = std::move(spliced);
    return true;
}

bool MultiTrackSession::setClipCustomParams(int trackIndex, int clipIndex, const pita::dsp::StudioDspParams& params) {
    if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks_.size())) return false;
    auto& clips = tracks_[static_cast<size_t>(trackIndex)].clips;
    if (clipIndex < 0 || clipIndex >= static_cast<int>(clips.size())) return false;
    clips[static_cast<size_t>(clipIndex)].hasCustomParams = true;
    clips[static_cast<size_t>(clipIndex)].customParams = params;
    return true;
}

int64_t MultiTrackSession::getTotalLengthSamples() const noexcept {
    int64_t maxEnd = 0;
    for (const auto& t : tracks_) {
        for (const auto& c : t.clips) {
            maxEnd = std::max(maxEnd, c.endSample());
        }
    }
    return maxEnd;
}

void MultiTrackSession::renderRange(int64_t startSample,
                                    int numSamples,
                                    const pita::dsp::StudioDspParams& globalParams,
                                    bool includeVocalTracks,
                                    bool includeBackingTracks,
                                    bool applyVocalDsp,
                                    std::vector<float>& outL,
                                    std::vector<float>& outR) const {
    outL.assign(static_cast<size_t>(numSamples), 0.0f);
    outR.assign(static_cast<size_t>(numSamples), 0.0f);
    if (numSamples <= 0) return;

    bool anySolo = false;
    for (const auto& t : tracks_) {
        if (t.solo) { anySolo = true; break; }
    }

    const int64_t endSample = startSample + numSamples;
    const int fadeLen = std::max(16, static_cast<int>(sampleRate_ * 0.005)); // 5 ms de-click edge fade

    for (const auto& track : tracks_) {
        if (track.muted) continue;
        if (anySolo && !track.solo) continue;
        if (track.isVocalTrack && !includeVocalTracks) continue;
        if (track.isBackingTrack && !includeBackingTracks) continue;

        const float trackGain = pita::dsp::dbToLinear(track.volumeDb);
        const float panL = std::cos((track.pan + 1.0f) * 0.25f * pita::dsp::kPi);
        const float panR = std::sin((track.pan + 1.0f) * 0.25f * pita::dsp::kPi);

        for (const auto& clip : track.clips) {
            if (clip.sourceAudio.empty() || clip.lengthSamples <= 0) continue;
            if (clip.endSample() <= startSample || clip.startSample >= endSample) continue;

            const int64_t overlapStart = std::max(startSample, clip.startSample);
            const int64_t overlapEnd = std::min(endSample, clip.endSample());
            const int64_t overlapLen = overlapEnd - overlapStart;
            if (overlapLen <= 0) continue;

            const float clipGain = pita::dsp::dbToLinear(clip.gainDb);

            if (track.isVocalTrack && applyVocalDsp) {
                // Process clip through PitaDspEngine with either clip-specific FX or global studio FX
                pita::dsp::PitaDspEngine clipEngine;
                clipEngine.prepare(sampleRate_, 512);
                auto clipParams = clip.hasCustomParams ? clip.customParams : globalParams;
                clipParams.mixer.micMuted = false;
                clipParams.mixer.monitorEnabled = true;
                clipParams.mixer.musicGainDb = -96.0f;

                std::vector<float> dryMono(static_cast<size_t>(overlapLen), 0.0f);
                std::vector<float> procL(static_cast<size_t>(overlapLen), 0.0f);
                std::vector<float> procR(static_cast<size_t>(overlapLen), 0.0f);

                const auto& src0 = clip.sourceAudio[0];
                for (int64_t k = 0; k < overlapLen; ++k) {
                    const int64_t clipLocal = (overlapStart + k) - clip.startSample;
                    const int64_t srcIdx = clip.sourceOffset + clipLocal;
                    float s = (srcIdx >= 0 && srcIdx < static_cast<int64_t>(src0.size())) ? src0[static_cast<size_t>(srcIdx)] : 0.0f;
                    // De-click edge fade
                    if (clipLocal < fadeLen) s *= static_cast<float>(clipLocal) / static_cast<float>(fadeLen);
                    if (clip.lengthSamples - 1 - clipLocal < fadeLen) {
                        s *= static_cast<float>(clip.lengthSamples - 1 - clipLocal) / static_cast<float>(fadeLen);
                    }
                    dryMono[static_cast<size_t>(k)] = s * clipGain;
                }

                // Process in 256-sample chunks for authentic low-latency behaviour
                for (int64_t pos = 0; pos < overlapLen; pos += 256) {
                    const int chunk = static_cast<int>(std::min<int64_t>(256, overlapLen - pos));
                    clipEngine.processBlock(dryMono.data() + pos, nullptr, nullptr,
                                            nullptr, nullptr,
                                            procL.data() + pos, procR.data() + pos,
                                            chunk, clipParams);
                }

                for (int64_t k = 0; k < overlapLen; ++k) {
                    const size_t outIdx = static_cast<size_t>((overlapStart - startSample) + k);
                    outL[outIdx] += procL[static_cast<size_t>(k)] * trackGain * panL;
                    outR[outIdx] += procR[static_cast<size_t>(k)] * trackGain * panR;
                }
            } else {
                // Direct stereo/mono playback (backing track or dry vocal)
                const auto& srcL = clip.sourceAudio[0];
                const auto& srcR = (clip.sourceAudio.size() > 1) ? clip.sourceAudio[1] : clip.sourceAudio[0];
                for (int64_t k = 0; k < overlapLen; ++k) {
                    const int64_t clipLocal = (overlapStart + k) - clip.startSample;
                    const int64_t srcIdx = clip.sourceOffset + clipLocal;
                    float sL = (srcIdx >= 0 && srcIdx < static_cast<int64_t>(srcL.size())) ? srcL[static_cast<size_t>(srcIdx)] : 0.0f;
                    float sR = (srcIdx >= 0 && srcIdx < static_cast<int64_t>(srcR.size())) ? srcR[static_cast<size_t>(srcIdx)] : 0.0f;
                    if (clipLocal < fadeLen) {
                        const float f = static_cast<float>(clipLocal) / static_cast<float>(fadeLen);
                        sL *= f; sR *= f;
                    }
                    if (clip.lengthSamples - 1 - clipLocal < fadeLen) {
                        const float f = static_cast<float>(clip.lengthSamples - 1 - clipLocal) / static_cast<float>(fadeLen);
                        sL *= f; sR *= f;
                    }
                    const size_t outIdx = static_cast<size_t>((overlapStart - startSample) + k);
                    outL[outIdx] += sL * clipGain * trackGain * panL;
                    outR[outIdx] += sR * clipGain * trackGain * panR;
                }
            }
        }
    }

    // Master safety limiter on rendered mixdown
    const float ceilLin = pita::dsp::dbToLinear(-0.2f);
    for (int i = 0; i < numSamples; ++i) {
        const size_t idx = static_cast<size_t>(i);
        if (std::abs(outL[idx]) > ceilLin * 0.9f) outL[idx] = std::tanh(outL[idx] / ceilLin) * ceilLin;
        if (std::abs(outR[idx]) > ceilLin * 0.9f) outR[idx] = std::tanh(outR[idx] / ceilLin) * ceilLin;
    }
}

} // namespace pita::audio
