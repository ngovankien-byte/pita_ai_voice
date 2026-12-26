#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace pita::dsp {

struct WavAudioData {
    int sampleRate = 48000;
    int numChannels = 2;
    std::vector<std::vector<float>> channels; // channels[ch][sample]
};

inline bool writeWavFile(const std::string& path, const WavAudioData& audio, int bitsPerSample = 24) {
    if (audio.numChannels <= 0 || audio.channels.empty()) return false;
    const size_t numSamples = audio.channels[0].size();
    const uint16_t channels = static_cast<uint16_t>(audio.numChannels);
    const uint32_t sampleRate = static_cast<uint32_t>(audio.sampleRate);
    const uint16_t bps = static_cast<uint16_t>(bitsPerSample == 32 ? 32 : (bitsPerSample == 16 ? 16 : 24));
    const uint16_t audioFormat = (bps == 32) ? 3 : 1; // 3 = IEEE float, 1 = PCM
    const uint16_t blockAlign = channels * (bps / 8);
    const uint32_t byteRate = sampleRate * blockAlign;
    const uint32_t dataSize = static_cast<uint32_t>(numSamples * blockAlign);
    const uint32_t riffSize = 36 + dataSize;

    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) return false;

    auto writeU32 = [&](uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
    auto writeU16 = [&](uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };

    out.write("RIFF", 4);
    writeU32(riffSize);
    out.write("WAVE", 4);

    out.write("fmt ", 4);
    writeU32(16);
    writeU16(audioFormat);
    writeU16(channels);
    writeU32(sampleRate);
    writeU32(byteRate);
    writeU16(blockAlign);
    writeU16(bps);

    out.write("data", 4);
    writeU32(dataSize);

    for (size_t i = 0; i < numSamples; ++i) {
        for (int ch = 0; ch < audio.numChannels; ++ch) {
            const float s = std::clamp(audio.channels[static_cast<size_t>(ch)][i], -1.0f, 1.0f);
            if (bps == 32) {
                out.write(reinterpret_cast<const char*>(&s), 4);
            } else if (bps == 24) {
                const int32_t q = static_cast<int32_t>(std::lrint(s * 8388607.0f));
                const uint8_t b[3] = {
                    static_cast<uint8_t>(q & 0xFF),
                    static_cast<uint8_t>((q >> 8) & 0xFF),
                    static_cast<uint8_t>((q >> 16) & 0xFF)
                };
                out.write(reinterpret_cast<const char*>(b), 3);
            } else {
                const int16_t q = static_cast<int16_t>(std::lrint(s * 32767.0f));
                out.write(reinterpret_cast<const char*>(&q), 2);
            }
        }
    }
    return out.good();
}

inline bool readWavFile(const std::string& path, WavAudioData& outAudio) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return false;

    char header[12]{};
    in.read(header, 12);
    if (std::memcmp(header, "RIFF", 4) != 0 || std::memcmp(header + 8, "WAVE", 4) != 0) {
        return false;
    }

    uint16_t audioFormat = 1, channels = 0, bps = 16;
    uint32_t sampleRate = 48000;
    std::vector<uint8_t> rawData;

    while (in.good() && !in.eof()) {
        char chunkId[4]{};
        uint32_t chunkSize = 0;
        in.read(chunkId, 4);
        in.read(reinterpret_cast<char*>(&chunkSize), 4);
        if (!in.good()) break;

        if (std::memcmp(chunkId, "fmt ", 4) == 0 && chunkSize >= 16) {
            in.read(reinterpret_cast<char*>(&audioFormat), 2);
            in.read(reinterpret_cast<char*>(&channels), 2);
            in.read(reinterpret_cast<char*>(&sampleRate), 4);
            in.ignore(6); // byteRate + blockAlign
            in.read(reinterpret_cast<char*>(&bps), 2);
            if (chunkSize > 16) in.ignore(chunkSize - 16);
        } else if (std::memcmp(chunkId, "data", 4) == 0) {
            rawData.resize(chunkSize);
            in.read(reinterpret_cast<char*>(rawData.data()), chunkSize);
            break;
        } else {
            in.ignore(chunkSize + (chunkSize & 1u));
        }
    }

    if (channels == 0 || rawData.empty()) return false;
    const size_t bytesPerSample = bps / 8;
    const size_t frameSize = channels * bytesPerSample;
    if (frameSize == 0) return false;
    const size_t numFrames = rawData.size() / frameSize;

    outAudio.sampleRate = static_cast<int>(sampleRate);
    outAudio.numChannels = static_cast<int>(channels);
    outAudio.channels.assign(channels, std::vector<float>(numFrames, 0.0f));

    for (size_t i = 0; i < numFrames; ++i) {
        for (size_t ch = 0; ch < channels; ++ch) {
            const uint8_t* p = rawData.data() + (i * frameSize + ch * bytesPerSample);
            float val = 0.0f;
            if (audioFormat == 3 && bps == 32) {
                std::memcpy(&val, p, 4);
            } else if (bps == 24) {
                int32_t q = (p[0]) | (p[1] << 8) | (p[2] << 16);
                if (q & 0x800000) q |= ~0xFFFFFF;
                val = static_cast<float>(q) / 8388608.0f;
            } else if (bps == 16) {
                int16_t q = 0;
                std::memcpy(&q, p, 2);
                val = static_cast<float>(q) / 32768.0f;
            }
            outAudio.channels[ch][i] = val;
        }
    }
    return true;
}

} // namespace pita::dsp
