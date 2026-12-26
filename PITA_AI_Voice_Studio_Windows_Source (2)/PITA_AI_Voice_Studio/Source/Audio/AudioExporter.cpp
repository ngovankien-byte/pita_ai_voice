#include "AudioExporter.h"
#include "../DSP/WavIo.h"
#include <algorithm>
#include <cmath>

#if JUCE_WINDOWS
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#endif

namespace pita::audio {

namespace {

#if JUCE_WINDOWS
bool encodeMp3ViaMediaFoundation(const std::vector<float>& left,
                                 const std::vector<float>& right,
                                 int sampleRate,
                                 int bitrateKbps,
                                 const juce::File& outputFile,
                                 juce::String& outError) {
    HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool didCoInit = SUCCEEDED(hrCo);

    HRESULT hrMf = MFStartup(MF_VERSION);
    if (FAILED(hrMf)) {
        if (didCoInit) CoUninitialize();
        outError = "Không khởi tạo được Windows Media Foundation.";
        return false;
    }

    IMFSinkWriter* writer = nullptr;
    IMFMediaType* outType = nullptr;
    IMFMediaType* inType = nullptr;
    DWORD streamIndex = 0;

    auto cleanup = [&]() {
        if (inType) inType->Release();
        if (outType) outType->Release();
        if (writer) writer->Release();
        MFShutdown();
        if (didCoInit) CoUninitialize();
    };

    const std::wstring wPath = outputFile.getFullPathName().toWideCharPointer();
    HRESULT hr = MFCreateSinkWriterFromURL(wPath.c_str(), nullptr, nullptr, &writer);
    if (FAILED(hr) || !writer) {
        cleanup();
        outError = "Không tạo được file MP3 đầu ra.";
        return false;
    }

    hr = MFCreateMediaType(&outType);
    if (SUCCEEDED(hr)) {
        outType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        outType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_MP3);
        outType->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
        outType->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, static_cast<UINT32>(sampleRate));
        outType->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, static_cast<UINT32>((bitrateKbps * 1000) / 8));
        hr = writer->AddStream(outType, &streamIndex);
    }

    if (SUCCEEDED(hr)) {
        hr = MFCreateMediaType(&inType);
        if (SUCCEEDED(hr)) {
            inType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
            inType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
            inType->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
            inType->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, static_cast<UINT32>(sampleRate));
            inType->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
            inType->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
            inType->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, static_cast<UINT32>(sampleRate * 4));
            hr = writer->SetInputMediaType(streamIndex, inType, nullptr);
        }
    }

    if (FAILED(hr)) {
        cleanup();
        outError = "Windows Media Foundation không hỗ trợ tần số mẫu này cho MP3 (hãy dùng 44100/48000 Hz).";
        return false;
    }

    hr = writer->BeginWriting();
    if (FAILED(hr)) {
        cleanup();
        outError = "Lỗi khi bắt đầu ghi file MP3.";
        return false;
    }

    const size_t totalSamples = std::min(left.size(), right.size());
    constexpr size_t kChunkFrames = 2048;
    LONGLONG pts = 0;

    for (size_t offset = 0; offset < totalSamples; offset += kChunkFrames) {
        const size_t frames = std::min(kChunkFrames, totalSamples - offset);
        const DWORD cbBytes = static_cast<DWORD>(frames * 4);

        IMFSample* mfSample = nullptr;
        IMFMediaBuffer* mfBuffer = nullptr;
        hr = MFCreateMemoryBuffer(cbBytes, &mfBuffer);
        if (FAILED(hr) || !mfBuffer) break;

        BYTE* pData = nullptr;
        hr = mfBuffer->Lock(&pData, nullptr, nullptr);
        if (SUCCEEDED(hr) && pData) {
            auto* pcm = reinterpret_cast<int16_t*>(pData);
            for (size_t i = 0; i < frames; ++i) {
                const float l = std::clamp(left[offset + i], -1.0f, 1.0f);
                const float r = std::clamp(right[offset + i], -1.0f, 1.0f);
                pcm[i * 2] = static_cast<int16_t>(std::lrint(l * 32767.0f));
                pcm[i * 2 + 1] = static_cast<int16_t>(std::lrint(r * 32767.0f));
            }
            mfBuffer->Unlock();
            mfBuffer->SetCurrentLength(cbBytes);
        }

        hr = MFCreateSample(&mfSample);
        if (SUCCEEDED(hr) && mfSample) {
            mfSample->AddBuffer(mfBuffer);
            const LONGLONG duration = (static_cast<LONGLONG>(frames) * 10000000LL) / sampleRate;
            mfSample->SetSampleTime(pts);
            mfSample->SetSampleDuration(duration);
            pts += duration;
            hr = writer->WriteSample(streamIndex, mfSample);
            mfSample->Release();
        }
        mfBuffer->Release();
        if (FAILED(hr)) break;
    }

    if (SUCCEEDED(hr)) {
        hr = writer->Finalize();
    }

    cleanup();
    if (FAILED(hr)) {
        outError = "Không thể hoàn tất xuất file MP3.";
        return false;
    }
    return true;
}
#endif

} // namespace

bool AudioExporter::exportSession(const MultiTrackSession& session,
                                  const pita::dsp::StudioDspParams& globalParams,
                                  const juce::File& outputFile,
                                  ExportFormat format,
                                  ExportStemMode stemMode,
                                  juce::String& outError) {
    const int64_t totalSamples = session.getTotalLengthSamples();
    if (totalSamples <= 0) {
        outError = "Chưa có đoạn thu âm hoặc nhạc nền để xuất.";
        return false;
    }

    bool includeVocal = true;
    bool includeBacking = (stemMode == ExportStemMode::FullMix);
    bool applyDsp = (stemMode != ExportStemMode::DryVocalOnly);

    std::vector<float> left, right;
    session.renderRange(0, static_cast<int>(totalSamples), globalParams,
                        includeVocal, includeBacking, applyDsp, left, right);

    return exportStereoBuffersToFile(left, right, session.getSampleRate(), outputFile, format, outError);
}

bool AudioExporter::exportStereoBuffersToFile(const std::vector<float>& left,
                                              const std::vector<float>& right,
                                              int sampleRate,
                                              const juce::File& outputFile,
                                              ExportFormat format,
                                              juce::String& outError) {
    if (left.empty() || right.empty()) {
        outError = "Dữ liệu âm thanh trống.";
        return false;
    }

    outputFile.getParentDirectory().createDirectory();

    const bool isMp3 = (format == ExportFormat::Mp3_128 || format == ExportFormat::Mp3_192 ||
                        format == ExportFormat::Mp3_256 || format == ExportFormat::Mp3_320);

    if (!isMp3) {
        int bps = 24;
        if (format == ExportFormat::Wav16Bit) bps = 16;
        else if (format == ExportFormat::Wav32BitFloat) bps = 32;

        pita::dsp::WavAudioData wav;
        wav.sampleRate = sampleRate;
        wav.numChannels = 2;
        wav.channels = {left, right};
        if (!pita::dsp::writeWavFile(outputFile.getFullPathName().toStdString(), wav, bps)) {
            outError = "Không thể ghi file WAV: " + outputFile.getFullPathName();
            return false;
        }
        return true;
    }

    int bitrate = 320;
    if (format == ExportFormat::Mp3_128) bitrate = 128;
    else if (format == ExportFormat::Mp3_192) bitrate = 192;
    else if (format == ExportFormat::Mp3_256) bitrate = 256;

    const juce::File lameExe = juce::File::getSpecialLocation(juce::File::currentExecutableFile)
                                   .getParentDirectory().getChildFile("lame.exe");
    if (lameExe.existsAsFile()) {
        juce::LAMEEncoderAudioFormat lameFormat(lameExe);
        if (auto outStream = std::unique_ptr<juce::FileOutputStream>(outputFile.createOutputStream())) {
            juce::StringPairArray meta;
            const int qualityIndex = (bitrate >= 320) ? 0 : (bitrate >= 256 ? 2 : (bitrate >= 192 ? 4 : 6));
            if (auto writer = std::unique_ptr<juce::AudioFormatWriter>(
                    lameFormat.createWriterFor(outStream.get(), sampleRate, 2, 16, meta, qualityIndex))) {
                outStream.release();
                juce::AudioBuffer<float> buf(2, static_cast<int>(left.size()));
                buf.copyFrom(0, 0, left.data(), static_cast<int>(left.size()));
                buf.copyFrom(1, 0, right.data(), static_cast<int>(right.size()));
                return writer->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());
            }
        }
    }

#if JUCE_WINDOWS
    return encodeMp3ViaMediaFoundation(left, right, sampleRate, bitrate, outputFile, outError);
#else
    outError = "Xuất MP3 cần Windows Media Foundation (Windows 10/11) hoặc lame.exe.";
    return false;
#endif
}

} // namespace pita::audio
