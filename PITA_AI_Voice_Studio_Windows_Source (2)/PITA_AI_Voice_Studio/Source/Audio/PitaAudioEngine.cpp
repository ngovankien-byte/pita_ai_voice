#include "PitaAudioEngine.h"
#include "../Presets/VoiceProfiles.h"
#include <algorithm>
#include <cmath>

namespace pita::audio {

PitaAudioEngine::PitaAudioEngine() {
    formatManager_.registerBasicFormats();
    activeParams_ = pita::presets::VoiceProfiles::getProfileParams(pita::dsp::AiVoiceProfileId::StudioVocal);
    visualSamples_.fill(0.0f);
}

PitaAudioEngine::~PitaAudioEngine() {
    shutdownAudio();
}

bool PitaAudioEngine::initializeAudio(juce::String& outWarning) {
    // 1. Tự động quét và ưu tiên kết nối Sound Card / Audio Interface / Micro thu âm (ASIO -> WASAPI Low Latency -> Default)
    juce::String autoMsg;
    if (autoDetectAndConnectSoundCard(autoMsg)) {
        outWarning = autoMsg;
        deviceManager_.addAudioCallback(this);
        return true;
    }

    // 2. Fallback: thử mở thiết bị mặc định của Windows
    juce::String err = deviceManager_.initialiseWithDefaultDevices(2, 2);
    if (err.isNotEmpty()) {
        juce::String errOut = deviceManager_.initialiseWithDefaultDevices(0, 2);
        if (errOut.isNotEmpty()) {
            outWarning = "Chưa tìm thấy thiết bị âm thanh: " + err;
            return false;
        }
        outWarning = "Không phát hiện Micro đầu vào (" + err + "). Đang chạy ở chế độ chỉ phát (Playback).";
    }

    if (auto* dev = deviceManager_.getCurrentAudioDevice()) {
        auto setup = deviceManager_.getAudioDeviceSetup();
        const auto sizes = dev->getAvailableBufferSizes();
        if (sizes.contains(128)) setup.bufferSize = 128;
        else if (sizes.contains(256)) setup.bufferSize = 256;
        if (dev->getAvailableSampleRates().contains(48000.0)) setup.sampleRate = 48000.0;
        deviceManager_.setAudioDeviceSetup(setup, true);
    }

    deviceManager_.addAudioCallback(this);
    return true;
}

bool PitaAudioEngine::autoDetectAndConnectSoundCard(juce::String& outStatusMessage) {
    const auto& types = deviceManager_.getAvailableDeviceTypes();
    if (types.isEmpty()) return false;

    auto scoreSoundCardName = [](const juce::String& name) -> int {
        const juce::String low = name.toLowerCase();
        int score = 0;
        // Các dòng Sound Card / Audio Interface phổ biến tại Việt Nam & phòng thu
        static const char* kSoundCardKeywords[] = {
            "asio", "focusrite", "scarlett", "steinberg", "ur22", "ur12", "ur44",
            "audient", "id4", "id14", "icon", "upod", "k10", "xox", "v8", "v10",
            "h9", "m-audio", "behringer", "umc", "roland", "yamaha", "ag03", "ag06",
            "motu", "ssl", "universal audio", "apollo", "presonus", "rode", "nt-usb",
            "shure", "mv7", "blue", "yeti", "maono", "fifine", "usb audio", "sound card",
            "soundcard", "interface", "line in", "microphone"
        };
        for (const char* kw : kSoundCardKeywords) {
            if (low.contains(kw)) score += 30;
        }
        if (low.contains("virtual") || low.contains("cable") || low.contains("steam") || low.contains("nvidia")) {
            score -= 20;
        }
        return score;
    };

    // Ưu tiên: 1. ASIO -> 2. Windows Audio (Low Latency Mode) -> 3. Windows Audio (WASAPI) -> 4. DirectSound
    juce::Array<juce::String> preferredTypes;
    preferredTypes.add("ASIO");
    preferredTypes.add("Windows Audio (Low Latency Mode)");
    preferredTypes.add("Windows Audio");
    preferredTypes.add("DirectSound");

    auto tryType = [&](juce::AudioIODeviceType* devType) -> bool {
        if (!devType) return false;
        devType->scanForDevices();
        const auto inputs = devType->getDeviceNames(true);
        const auto outputs = devType->getDeviceNames(false);
        if (outputs.isEmpty()) return false;

        juce::String bestIn;
        int bestInScore = -9999;
        for (const auto& name : inputs) {
            int sc = scoreSoundCardName(name);
            if (sc > bestInScore) {
                bestInScore = sc;
                bestIn = name;
            }
        }

        juce::String bestOut;
        int bestOutScore = -9999;
        for (const auto& name : outputs) {
            int sc = scoreSoundCardName(name);
            // Nếu đầu vào và đầu ra cùng thuộc 1 Sound Card -> cộng điểm ưu tiên đồng bộ
            if (bestIn.isNotEmpty() && name.substring(0, 8).equalsIgnoreCase(bestIn.substring(0, 8))) {
                sc += 40;
            }
            if (sc > bestOutScore) {
                bestOutScore = sc;
                bestOut = name;
            }
        }

        if (bestOut.isEmpty()) bestOut = outputs[0];
        if (bestIn.isEmpty() && !inputs.isEmpty()) bestIn = inputs[0];

        deviceManager_.setCurrentAudioDeviceType(devType->getTypeName(), true);
        juce::AudioDeviceManager::AudioDeviceSetup setup;
        deviceManager_.getAudioDeviceSetup(setup);
        setup.inputDeviceName = bestIn;
        setup.outputDeviceName = bestOut;
        setup.useDefaultInputChannels = true;
        setup.useDefaultOutputChannels = true;
        setup.sampleRate = 48000.0;
        setup.bufferSize = 128;

        juce::String err = deviceManager_.setAudioDeviceSetup(setup, true);
        if (err.isNotEmpty()) {
            // Thử lại với buffer 256 và sample rate mặc định nếu 48k/128 không khớp thiết bị
            setup.bufferSize = 256;
            setup.sampleRate = 0.0;
            err = deviceManager_.setAudioDeviceSetup(setup, true);
        }

        if (err.isEmpty() && deviceManager_.getCurrentAudioDevice() != nullptr) {
            if (bestIn.isNotEmpty()) {
                outStatusMessage = "Đã tự động kết nối Sound Card: [" + devType->getTypeName() + "] "
                                 + bestIn + " -> " + bestOut + " (Sẵn sàng hát ngay!)";
            } else {
                outStatusMessage = "Đã kết nối đầu ra [" + bestOut + "]. Chưa thấy micro đầu vào.";
            }
            return true;
        }
        return false;
    };

    for (const auto& typeName : preferredTypes) {
        for (auto* t : types) {
            if (t->getTypeName().equalsIgnoreCase(typeName)) {
                if (tryType(t)) return true;
            }
        }
    }

    for (auto* t : types) {
        if (tryType(t)) return true;
    }

    return false;
}

juce::String PitaAudioEngine::getActiveAudioRouteSummary() const {
    if (auto* dev = deviceManager_.getCurrentAudioDevice()) {
        const auto setup = deviceManager_.getAudioDeviceSetup();
        const juce::String inName = setup.inputDeviceName.isNotEmpty() ? setup.inputDeviceName : "Không có Mic";
        const juce::String outName = setup.outputDeviceName.isNotEmpty() ? setup.outputDeviceName : dev->getName();
        return "Sound Card: " + inName + "  ->  " + outName
             + " (" + juce::String(static_cast<int>(dev->getCurrentSampleRate())) + " Hz / "
             + juce::String(dev->getCurrentBufferSizeSamples()) + " smp)";
    }
    return "Chưa kết nối Sound Card";
}

void PitaAudioEngine::shutdownAudio() {
    deviceManager_.removeAudioCallback(this);
    deviceManager_.closeAudioDevice();
    vstManager_.releaseResources();
}

void PitaAudioEngine::setParams(const pita::dsp::StudioDspParams& newParams) {
    std::lock_guard<std::mutex> lock(paramMutex_);
    activeParams_ = newParams;
}

pita::dsp::StudioDspParams PitaAudioEngine::getParams() const {
    std::lock_guard<std::mutex> lock(paramMutex_);
    return activeParams_;
}

bool PitaAudioEngine::loadBackingTrack(const juce::File& file, juce::String& outError) {
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager_.createReaderFor(file));
    if (!reader) {
        outError = "Không thể đọc file nhạc nền (hỗ trợ MP3, WAV): " + file.getFileName();
        return false;
    }

    const int numSrcSamples = static_cast<int>(reader->lengthInSamples);
    const int numSrcChannels = static_cast<int>(reader->numChannels);
    if (numSrcSamples <= 0 || numSrcChannels <= 0) {
        outError = "File nhạc nền không chứa dữ liệu âm thanh.";
        return false;
    }

    juce::AudioBuffer<float> rawBuf(numSrcChannels, numSrcSamples);
    reader->read(&rawBuf, 0, numSrcSamples, 0, true, true);

    const double targetSr = currentSampleRate_.load();
    const double srcSr = reader->sampleRate;

    juce::AudioBuffer<float> stereoResampled;
    if (std::abs(targetSr - srcSr) > 1.0) {
        const double ratio = targetSr / srcSr;
        const int targetLen = static_cast<int>(std::ceil(numSrcSamples * ratio));
        stereoResampled.setSize(2, targetLen);
        for (int ch = 0; ch < 2; ++ch) {
            const int srcCh = std::min(ch, numSrcChannels - 1);
            const float* srcPtr = rawBuf.getReadPointer(srcCh);
            float* dstPtr = stereoResampled.getWritePointer(ch);
            for (int i = 0; i < targetLen; ++i) {
                const double srcPos = static_cast<double>(i) / ratio;
                const int idx0 = std::clamp(static_cast<int>(srcPos), 0, numSrcSamples - 1);
                const int idx1 = std::min(idx0 + 1, numSrcSamples - 1);
                const float frac = static_cast<float>(srcPos - idx0);
                dstPtr[i] = srcPtr[idx0] * (1.0f - frac) + srcPtr[idx1] * frac;
            }
        }
    } else {
        stereoResampled.setSize(2, numSrcSamples);
        for (int ch = 0; ch < 2; ++ch) {
            const int srcCh = std::min(ch, numSrcChannels - 1);
            stereoResampled.copyFrom(ch, 0, rawBuf, srcCh, 0, numSrcSamples);
        }
    }

    {
        std::lock_guard<std::mutex> lock(backingMutex_);
        backingBuffer_ = std::move(stereoResampled);
        backingName_ = file.getFileName();
        backingSamplePos_.store(0);
    }

    // Also place backing track onto Track 3 of MultiTrackSession
    {
        std::lock_guard<std::mutex> sLock(sessionMutex_);
        if (session_.getTracks().size() >= 3) {
            session_.getTracks()[2].clips.clear();
            std::vector<std::vector<float>> chData(2, std::vector<float>(static_cast<size_t>(backingBuffer_.getNumSamples())));
            std::copy_n(backingBuffer_.getReadPointer(0), backingBuffer_.getNumSamples(), chData[0].begin());
            std::copy_n(backingBuffer_.getReadPointer(1), backingBuffer_.getNumSamples(), chData[1].begin());
            session_.addClipToTrack(2, file.getFileNameWithoutExtension().toStdString(), 0, std::move(chData));
        }
    }

    return true;
}

void PitaAudioEngine::setBackingPlaying(bool shouldPlay) {
    backingPlaying_.store(shouldPlay);
}

void PitaAudioEngine::setBackingPositionSeconds(double sec) {
    const int64_t s = std::max<int64_t>(0, static_cast<int64_t>(sec * currentSampleRate_.load()));
    backingSamplePos_.store(s);
}

double PitaAudioEngine::getBackingPositionSeconds() const noexcept {
    return static_cast<double>(backingSamplePos_.load()) / std::max(8000.0, currentSampleRate_.load());
}

double PitaAudioEngine::getBackingLengthSeconds() const noexcept {
    std::lock_guard<std::mutex> lock(backingMutex_);
    return static_cast<double>(backingBuffer_.getNumSamples()) / std::max(8000.0, currentSampleRate_.load());
}

juce::String PitaAudioEngine::getBackingTrackName() const {
    std::lock_guard<std::mutex> lock(backingMutex_);
    return backingName_.isEmpty() ? "Chưa chọn nhạc nền (MP3 / WAV)" : backingName_;
}

void PitaAudioEngine::startRecording(int targetVocalTrackIndex) {
    if (recording_.load()) return;

    const int sr = static_cast<int>(currentSampleRate_.load());
    const size_t reserveSamples = static_cast<size_t>(sr) * 600; // Pre-allocate 10 mins capacity off audio thread

    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        recordTargetTrack_ = std::clamp(targetVocalTrackIndex, 0, std::max(0, static_cast<int>(session_.getTracks().size()) - 1));
        recordDryMono_.assign(reserveSamples, 0.0f);
        recordMusicL_.assign(reserveSamples, 0.0f);
        recordMusicR_.assign(reserveSamples, 0.0f);
        recordedSamples_.store(0);
    }

    transportMode_.store(EngineTransportMode::LiveMonitor);
    recording_.store(true);
}

void PitaAudioEngine::stopRecordingAndCommit() {
    if (!recording_.load()) return;
    recording_.store(false);

    const int64_t count = recordedSamples_.load();
    if (count <= 64) return;

    std::lock_guard<std::mutex> lock(sessionMutex_);
    recordDryMono_.resize(static_cast<size_t>(count));
    const int clipIdx = static_cast<int>(session_.getTracks()[static_cast<size_t>(recordTargetTrack_)].clips.size()) + 1;
    session_.addClipToTrack(recordTargetTrack_,
                            "Thu_Am_" + std::to_string(clipIdx),
                            0,
                            {recordDryMono_});
}

double PitaAudioEngine::getRecordingDurationSeconds() const noexcept {
    return static_cast<double>(recordedSamples_.load()) / std::max(8000.0, currentSampleRate_.load());
}

void PitaAudioEngine::setTransportMode(EngineTransportMode mode) {
    if (mode == EngineTransportMode::StudioPlayback) {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        const int64_t total = session_.getTotalLengthSamples();
        if (total > 0) {
            const auto params = getParams();
            session_.renderRange(0, static_cast<int>(total), params, true, true, true, studioMixL_, studioMixR_);
        } else {
            studioMixL_.clear();
            studioMixR_.clear();
        }
        studioPlayhead_.store(0);
    }
    transportMode_.store(mode);
}

void PitaAudioEngine::setStudioPlaying(bool shouldPlay) {
    if (shouldPlay && transportMode_.load() != EngineTransportMode::StudioPlayback) {
        setTransportMode(EngineTransportMode::StudioPlayback);
    }
    studioPlaying_.store(shouldPlay);
}

void PitaAudioEngine::setStudioPlayheadSeconds(double sec) {
    const int64_t s = std::max<int64_t>(0, static_cast<int64_t>(sec * currentSampleRate_.load()));
    studioPlayhead_.store(s);
}

double PitaAudioEngine::getStudioPlayheadSeconds() const noexcept {
    return static_cast<double>(studioPlayhead_.load()) / std::max(8000.0, currentSampleRate_.load());
}

pita::dsp::DspTelemetry PitaAudioEngine::getTelemetry() const {
    std::lock_guard<std::mutex> lock(telemetryMutex_);
    return lastTelemetry_;
}

void PitaAudioEngine::getVisualWaveform(std::array<float, 256>& outSamples) const {
    std::lock_guard<std::mutex> lock(telemetryMutex_);
    outSamples = visualSamples_;
}

double PitaAudioEngine::getEstimatedLatencyMs() const noexcept {
    if (auto* dev = deviceManager_.getCurrentAudioDevice()) {
        const double sr = std::max(8000.0, dev->getCurrentSampleRate());
        const double hwBufMs = (static_cast<double>(dev->getCurrentBufferSizeSamples()) / sr) * 1000.0;
        const double ioLatMs = ((dev->getInputLatencyInSamples() + dev->getOutputLatencyInSamples()) / sr) * 1000.0;
        const double dspLookaheadMs = 11.5; // Shifter grain + 1.5 ms limiter lookahead
        return (ioLatMs > 0.1 ? ioLatMs : hwBufMs * 2.0) + dspLookaheadMs;
    }
    return 15.0;
}

juce::String PitaAudioEngine::getLastDeviceError() const {
    std::lock_guard<std::mutex> lock(errorMutex_);
    return lastDeviceError_;
}

void PitaAudioEngine::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    const double sr = device ? device->getCurrentSampleRate() : 48000.0;
    const int bs = device ? device->getCurrentBufferSizeSamples() : 512;

    currentSampleRate_.store(sr);
    currentBufferSize_.store(bs);

    dspEngine_.prepare(sr, std::max(2048, bs));
    vstManager_.prepare(sr, std::max(2048, bs));

    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        session_.setSampleRate(static_cast<int>(sr));
    }

    const int maxN = std::max(2048, bs);
    vstWorkBuffer_.setSize(2, maxN);
    tmpMicMono_.assign(static_cast<size_t>(maxN), 0.0f);
    tmpMixL_.assign(static_cast<size_t>(maxN), 0.0f);
    tmpMixR_.assign(static_cast<size_t>(maxN), 0.0f);
    tmpVocL_.assign(static_cast<size_t>(maxN), 0.0f);
    tmpVocR_.assign(static_cast<size_t>(maxN), 0.0f);
    tmpMusicL_.assign(static_cast<size_t>(maxN), 0.0f);
    tmpMusicR_.assign(static_cast<size_t>(maxN), 0.0f);
}

void PitaAudioEngine::audioDeviceStopped() {
    dspEngine_.reset();
}

void PitaAudioEngine::audioDeviceError(const juce::String& errorMessage) {
    std::lock_guard<std::mutex> lock(errorMutex_);
    lastDeviceError_ = errorMessage;
}

void PitaAudioEngine::audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                                       int numInputChannels,
                                                       float* const* outputChannelData,
                                                       int numOutputChannels,
                                                       int numSamples,
                                                       const juce::AudioIODeviceCallbackContext&) {
    for (int ch = 0; ch < numOutputChannels; ++ch) {
        if (outputChannelData[ch]) {
            juce::FloatVectorOperations::clear(outputChannelData[ch], numSamples);
        }
    }

    if (numSamples <= 0 || numSamples > static_cast<int>(tmpMixL_.size())) return;

    // Studio Multi-Track Playback Mode
    if (transportMode_.load() == EngineTransportMode::StudioPlayback) {
        if (studioPlaying_.load() && !studioMixL_.empty()) {
            int64_t pos = studioPlayhead_.load();
            const int64_t total = static_cast<int64_t>(studioMixL_.size());
            for (int i = 0; i < numSamples; ++i) {
                float sL = 0.0f, sR = 0.0f;
                if (pos < total) {
                    sL = studioMixL_[static_cast<size_t>(pos)];
                    sR = studioMixR_[static_cast<size_t>(pos)];
                    pos++;
                } else {
                    studioPlaying_.store(false);
                }
                if (numOutputChannels >= 1 && outputChannelData[0]) outputChannelData[0][i] = sL;
                if (numOutputChannels >= 2 && outputChannelData[1]) outputChannelData[1][i] = sR;
                visualSamples_[static_cast<size_t>(visualWriteIdx_)] = 0.5f * (sL + sR);
                visualWriteIdx_ = (visualWriteIdx_ + 1) % 256;
            }
            studioPlayhead_.store(pos);
        }
        return;
    }

    // Live Monitor & Record Mode
    pita::dsp::StudioDspParams params;
    {
        std::unique_lock<std::mutex> pLock(paramMutex_, std::try_to_lock);
        if (pLock.owns_lock()) params = activeParams_;
        else params = activeParams_;
    }

    // Mix down mono microphone input (handles Mono or Dual-mono Sound Card channels safely)
    const float* micCh0 = (numInputChannels >= 1 && inputChannelData && inputChannelData[0]) ? inputChannelData[0] : nullptr;
    const float* micCh1 = (numInputChannels >= 2 && inputChannelData && inputChannelData[1]) ? inputChannelData[1] : nullptr;

    std::fill_n(tmpMusicL_.begin(), numSamples, 0.0f);
    std::fill_n(tmpMusicR_.begin(), numSamples, 0.0f);

    if (backingPlaying_.load()) {
        std::unique_lock<std::mutex> bLock(backingMutex_, std::try_to_lock);
        if (bLock.owns_lock() && backingBuffer_.getNumSamples() > 0) {
            int64_t pos = backingSamplePos_.load();
            const int64_t len = backingBuffer_.getNumSamples();
            const float* bL = backingBuffer_.getReadPointer(0);
            const float* bR = backingBuffer_.getReadPointer(std::min(1, backingBuffer_.getNumChannels() - 1));

            for (int i = 0; i < numSamples; ++i) {
                if (pos >= len) {
                    backingPlaying_.store(false);
                    break;
                }
                tmpMusicL_[static_cast<size_t>(i)] = bL[pos];
                tmpMusicR_[static_cast<size_t>(i)] = bR[pos];
                pos++;
            }
            backingSamplePos_.store(pos);
        }
    }

    // Combine stereo mic inputs if dual-channel interface has signal on Ch2
    for (int i = 0; i < numSamples; ++i) {
        float s = micCh0 ? micCh0[i] : 0.0f;
        if (micCh1 && std::abs(micCh1[i]) > std::abs(s) * 1.1f) {
            s = (s + micCh1[i]) * 0.707f;
        }
        tmpMicMono_[static_cast<size_t>(i)] = s;
    }

    // Core PITA AI DSP Engine
    dspEngine_.processBlock(tmpMicMono_.data(),
                            tmpMusicL_.data(), tmpMusicR_.data(),
                            tmpMixL_.data(), tmpMixR_.data(),
                            tmpVocL_.data(), tmpVocR_.data(),
                            numSamples, params);

    // Inline External VST3 Plugin Processing on processed stereo vocal
    if (vstManager_.hasPluginInSlot(0) || vstManager_.hasPluginInSlot(1) ||
        vstManager_.hasPluginInSlot(2) || vstManager_.hasPluginInSlot(3)) {
        vstWorkBuffer_.copyFrom(0, 0, tmpVocL_.data(), numSamples);
        vstWorkBuffer_.copyFrom(1, 0, tmpVocR_.data(), numSamples);
        juce::AudioBuffer<float> slice(vstWorkBuffer_.getArrayOfWritePointers(), 2, numSamples);
        vstManager_.processStereo(slice);

        const float musicGain = pita::dsp::dbToLinear(params.mixer.musicGainDb);
        const float masterGain = pita::dsp::dbToLinear(params.mixer.masterGainDb);
        const float monScale = params.mixer.monitorEnabled ? 1.0f : 0.0f;
        const float ceilLin = params.mixer.obsLivestreamMode ? pita::dsp::dbToLinear(-1.0f) : pita::dsp::dbToLinear(-0.2f);

        for (int i = 0; i < numSamples; ++i) {
            const float vL = slice.getSample(0, i);
            const float vR = slice.getSample(1, i);
            tmpMixL_[static_cast<size_t>(i)] = std::clamp((vL * monScale + tmpMusicL_[static_cast<size_t>(i)] * musicGain) * masterGain, -ceilLin, ceilLin);
            tmpMixR_[static_cast<size_t>(i)] = std::clamp((vR * monScale + tmpMusicR_[static_cast<size_t>(i)] * musicGain) * masterGain, -ceilLin, ceilLin);
        }
    }

    // Write output to speakers / headphones / OBS virtual output
    for (int i = 0; i < numSamples; ++i) {
        if (numOutputChannels >= 1 && outputChannelData[0]) outputChannelData[0][i] = tmpMixL_[static_cast<size_t>(i)];
        if (numOutputChannels >= 2 && outputChannelData[1]) outputChannelData[1][i] = tmpMixR_[static_cast<size_t>(i)];
    }

    // Capture live dry vocal into pre-allocated recording buffer (zero allocations!)
    if (recording_.load()) {
        int64_t recPos = recordedSamples_.load();
        const int64_t cap = static_cast<int64_t>(recordDryMono_.size());
        const int toCopy = static_cast<int>(std::min<int64_t>(numSamples, std::max<int64_t>(0, cap - recPos)));
        for (int i = 0; i < toCopy; ++i) {
            recordDryMono_[static_cast<size_t>(recPos + i)] = tmpMicMono_[static_cast<size_t>(i)];
        }
        recordedSamples_.store(recPos + toCopy);
    }

    // Snapshot telemetry & 3D waveform ring
    {
        std::unique_lock<std::mutex> tLock(telemetryMutex_, std::try_to_lock);
        if (tLock.owns_lock()) {
            lastTelemetry_ = dspEngine_.getTelemetry();
            const int step = std::max(1, numSamples / 32);
            for (int i = 0; i < numSamples; i += step) {
                visualSamples_[static_cast<size_t>(visualWriteIdx_)] = 0.5f * (tmpMixL_[static_cast<size_t>(i)] + tmpMixR_[static_cast<size_t>(i)]);
                visualWriteIdx_ = (visualWriteIdx_ + 1) % 256;
            }
        }
    }
}

} // namespace pita::audio
