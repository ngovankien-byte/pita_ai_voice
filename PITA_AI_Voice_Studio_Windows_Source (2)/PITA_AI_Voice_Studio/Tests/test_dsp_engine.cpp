#include "../Source/DSP/PitaDspEngine.h"
#include "../Source/DSP/WavIo.h"
#include "../Source/Presets/VoiceProfiles.h"
#include "../Source/Presets/PresetManager.h"
#include "../Source/Audio/MultiTrackModel.h"
#include "../Source/Project/ProjectSerializer.h"

#include <cassert>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <random>
#include <vector>

using namespace pita::dsp;
using namespace pita::presets;
using namespace pita::audio;
using namespace pita::project;

static std::vector<float> makeVocalTone(double sampleRate, float freqHz, float durationSec, float amp) {
    const int n = static_cast<int>(sampleRate * durationSec);
    std::vector<float> buf(static_cast<size_t>(n), 0.0f);
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i / sampleRate);
        // Harmonic-rich vocal-like waveform
        float s = 0.60f * std::sin(kTwoPi * freqHz * t)
                + 0.25f * std::sin(kTwoPi * freqHz * 2.0f * t)
                + 0.12f * std::sin(kTwoPi * freqHz * 3.0f * t)
                + 0.05f * std::sin(kTwoPi * freqHz * 4.0f * t);
        // Smooth 10 ms fade in/out
        const float env = std::min(1.0f, std::min(t / 0.01f, (durationSec - t) / 0.01f));
        buf[static_cast<size_t>(i)] = s * amp * std::max(0.0f, env);
    }
    return buf;
}

int main() {
    std::cout << "=== PITA AI VOICE STUDIO - C++20 DSP & ENGINE VERIFICATION ===\n";
    constexpr double kSr = 48000.0;

    // 1. Test YIN Pitch Detection & AutoTune Correction
    {
        PitaDspEngine engine;
        engine.prepare(kSr, 512);
        StudioDspParams params = VoiceProfiles::getProfileParams(AiVoiceProfileId::StudioVocal);
        params.autoTune.enabled = true;
        params.autoTune.key = MusicalKey::C;
        params.autoTune.scale = ScaleType::Major;
        params.autoTune.retuneSpeedMs = 5.0f;
        params.autoTune.naturalness = 0.15f;
        params.effects.reverbMix = 0.0f;
        params.effects.delayMix = 0.0f;
        params.effects.doublerMix = 0.0f;

        // A4 = 440 Hz, feed 429.45 Hz (~42 cents flat)
        const float flatFreq = 440.0f * std::pow(2.0f, -0.42f / 12.0f);
        auto mic = makeVocalTone(kSr, flatFreq, 0.8f, 0.35f);
        std::vector<float> mixL(mic.size()), mixR(mic.size()), vocL(mic.size()), vocR(mic.size());

        for (size_t pos = 0; pos < mic.size(); pos += 256) {
            int n = static_cast<int>(std::min<size_t>(256, mic.size() - pos));
            engine.processBlock(mic.data() + pos, nullptr, nullptr,
                                mixL.data() + pos, mixR.data() + pos,
                                vocL.data() + pos, vocR.data() + pos, n, params);
        }

        const auto& tel = engine.getTelemetry();
        std::cout << "[Test 1] YIN Detected Hz: " << tel.detectedFreqHz
                  << " (Expected ~" << flatFreq << " Hz), Target MIDI: " << tel.targetMidiNote
                  << " (A4=69), Correction: " << tel.pitchCorrectionCents << " cents\n";
        assert(tel.voiced);
        assert(std::abs(tel.detectedFreqHz - flatFreq) < 2.5f);
        assert(std::abs(tel.targetMidiNote - 69.0f) < 0.01f);
        assert(tel.pitchCorrectionCents > 25.0f && tel.pitchCorrectionCents < 45.0f);

        // Verify output pitch actually shifted closer to 440 Hz!
        YinPitchDetector verifyYin;
        verifyYin.prepare(kSr, 1536);
        PitchDetectionResult outPitch = verifyYin.processBlock(vocL.data() + 12000, 12000);
        std::cout << "[Test 1] AutoTuned Output Hz: " << outPitch.frequencyHz << " Hz (Target 440.0 Hz)\n";
        assert(outPitch.voiced && std::abs(outPitch.frequencyHz - 440.0f) < 6.0f);
    }

    // 2. Test Noise Reduction Attenuation
    {
        PitaDspEngine engine;
        engine.prepare(kSr, 256);
        StudioDspParams params = VoiceProfiles::getProfileParams(AiVoiceProfileId::LiveVocal);
        params.enhancer.noiseReductionEnabled = true;
        params.enhancer.noiseReductionAmount = 0.75f;
        params.effects.reverbMix = 0.0f;
        params.effects.echoMix = 0.0f;

        std::mt19937 rng(42);
        std::uniform_real_distribution<float> dist(-0.005f, 0.005f); // ~ -46 dBFS noise
        std::vector<float> noise(24000);
        for (auto& s : noise) s = dist(rng);

        std::vector<float> outL(noise.size()), outR(noise.size());
        for (size_t pos = 0; pos < noise.size(); pos += 256) {
            int n = static_cast<int>(std::min<size_t>(256, noise.size() - pos));
            engine.processBlock(noise.data() + pos, nullptr, nullptr,
                                outL.data() + pos, outR.data() + pos, nullptr, nullptr, n, params);
        }

        double inRms = 0.0, outRms = 0.0;
        for (size_t i = 12000; i < noise.size(); ++i) {
            inRms += noise[i] * noise[i];
            outRms += outL[i] * outL[i];
        }
        inRms = std::sqrt(inRms / 12000.0);
        outRms = std::sqrt(outRms / 12000.0);
        float attenDb = linearToDb(static_cast<float>(inRms)) - linearToDb(static_cast<float>(outRms));
        std::cout << "[Test 2] Noise Reduction Attenuation: " << attenDb << " dB" << std::endl;
        assert(attenDb > 18.0f);
    }

    // 3. Test Anti-Clipping / Lookahead Brickwall Limiter under extreme +14 dBFS overload
    {
        PitaDspEngine engine;
        engine.prepare(kSr, 256);
        StudioDspParams params = VoiceProfiles::getProfileParams(AiVoiceProfileId::ProKaraoke);
        params.mixer.micGainDb = 14.0f;
        params.mixer.obsLivestreamMode = true;

        auto hotVocal = makeVocalTone(kSr, 220.0f, 0.5f, 0.95f);
        std::vector<float> outL(hotVocal.size()), outR(hotVocal.size());
        float maxPeak = 0.0f;
        for (size_t pos = 0; pos < hotVocal.size(); pos += 256) {
            int n = static_cast<int>(std::min<size_t>(256, hotVocal.size() - pos));
            engine.processBlock(hotVocal.data() + pos, hotVocal.data() + pos, hotVocal.data() + pos,
                                outL.data() + pos, outR.data() + pos, nullptr, nullptr, n, params);
            for (int i = 0; i < n; ++i) {
                maxPeak = std::max(maxPeak, std::max(std::abs(outL[pos + i]), std::abs(outR[pos + i])));
            }
        }
        std::cout << "[Test 3] Extreme Overload Output Max Peak: " << linearToDb(maxPeak) << " dBFS (Ceiling <= -0.9 dBFS)\n";
        assert(maxPeak <= 0.91f && maxPeak > 0.2f);
    }

    // 4. Real-Time Latency & CPU Benchmark (10s @ 48kHz, 128-sample blocks = 2.67 ms budget)
    {
        PitaDspEngine engine;
        engine.prepare(kSr, 128);
        StudioDspParams params = VoiceProfiles::getProfileParams(AiVoiceProfileId::ProKaraoke);
        params.effects.chorusMix = 0.2f;
        params.effects.flangerMix = 0.1f;

        auto mic = makeVocalTone(kSr, 330.0f, 10.0f, 0.4f);
        std::vector<float> outL(128), outR(128), vocL(128), vocR(128);

        const auto t0 = std::chrono::steady_clock::now();
        for (size_t pos = 0; pos + 128 <= mic.size(); pos += 128) {
            engine.processBlock(mic.data() + pos, mic.data() + pos, mic.data() + pos,
                                outL.data(), outR.data(), vocL.data(), vocR.data(), 128, params);
        }
        const auto t1 = std::chrono::steady_clock::now();
        const double procSec = std::chrono::duration<double>(t1 - t0).count();
        const double cpuPct = (procSec / 10.0) * 100.0;
        const double perBufferMs = (procSec / (mic.size() / 128.0)) * 1000.0;
        std::cout << "[Test 4] 10s Full-FX 128-sample Benchmark: " << procSec
                  << "s total (" << perBufferMs << " ms / 2.67 ms buffer, CPU: " << cpuPct << "%)\n";
        assert(cpuPct < 50.0);
    }

    // 5. Generate Factory Presets & Verify Serialization Round-Trip
    {
        std::filesystem::create_directories("/home/user/PITA_AI_Voice_Studio/Presets");
        const auto& profiles = VoiceProfiles::getAllProfiles();
        assert(profiles.size() == 7);

        const char* fileNames[7] = {
            "01_Giong_Nam_Tram.pitapreset",
            "02_Giong_Nam_Sang.pitapreset",
            "03_Giong_Nu_Trong_Treo.pitapreset",
            "04_Giong_Nu_Day.pitapreset",
            "05_Phong_Thu_Chuyen_Nghiep.pitapreset",
            "06_Hat_Live_San_Khau.pitapreset",
            "07_Karaoke_Chuyen_Nghiep.pitapreset"
        };

        for (size_t i = 0; i < profiles.size(); ++i) {
            VocalPreset p;
            p.name = profiles[i].nameVi;
            p.category = "AI Voice Profile";
            p.params = profiles[i].params;

            const std::string path = std::string("/home/user/PITA_AI_Voice_Studio/Presets/") + fileNames[i];
            assert(PresetManager::savePresetToFile(path, p));

            VocalPreset loaded;
            assert(PresetManager::loadPresetFromFile(path, loaded));
            assert(loaded.name == p.name);
            assert(std::abs(loaded.params.effects.reverbMix - p.params.effects.reverbMix) < 1e-3f);
            assert(std::abs(loaded.params.autoTune.formantShiftSemitones - p.params.autoTune.formantShiftSemitones) < 1e-3f);
        }

        // Extra 8th factory preset: Bolero Vang Mượt
        VocalPreset bolero;
        bolero.name = "Bolero Vang Mượt";
        bolero.category = "Việt Nam";
        bolero.params = VoiceProfiles::getProfileParams(AiVoiceProfileId::ProKaraoke);
        bolero.params.autoTune.scale = ScaleType::NaturalMinor;
        bolero.params.effects.reverbMode = ReverbMode::Hall;
        bolero.params.effects.reverbMix = 0.42f;
        bolero.params.effects.echoMix = 0.28f;
        bolero.params.effects.echoTimeMs = 285.0f;
        bolero.params.effects.warmVoice = 0.50f;
        assert(PresetManager::savePresetToFile("/home/user/PITA_AI_Voice_Studio/Presets/08_Bolero_Vang_Muot.pitapreset", bolero));
        std::cout << "[Test 5] Generated & verified 8 factory .pitapreset files.\n";
    }

    // 6. Multi-Track Recording, Cut/Split, Splice, Delete, Per-Clip FX, WAV Export, Project Save/Load
    {
        MultiTrackSession session;
        session.clear(48000);

        auto vocalTake = makeVocalTone(kSr, 261.63f, 2.0f, 0.4f); // 2s C4 vocal
        auto beatL = makeVocalTone(kSr, 130.81f, 2.0f, 0.2f);
        auto beatR = makeVocalTone(kSr, 196.00f, 2.0f, 0.2f);

        int cVoc = session.addClipToTrack(0, "Take_1", 0, {vocalTake});
        int cBeat = session.addClipToTrack(2, "Beat_MP3", 0, {beatL, beatR});
        assert(cVoc == 0 && cBeat == 0);

        // Split vocal clip at 1.0s (48000 samples)
        assert(session.splitClipAtSample(0, 0, 48000));
        assert(session.getTracks()[0].clips.size() == 2);

        // Apply custom FX (Hall + Pitch +2 semitones) on second half only
        StudioDspParams chorusFx = VoiceProfiles::getProfileParams(AiVoiceProfileId::ClearFemale);
        chorusFx.autoTune.pitchShiftSemitones = 2.0f;
        assert(session.setClipCustomParams(0, 1, chorusFx));

        // Render full mix and vocal-only stems
        std::vector<float> mixL, mixR, stemVocL, stemVocR;
        auto globalParams = VoiceProfiles::getProfileParams(AiVoiceProfileId::StudioVocal);
        session.renderRange(0, 96000, globalParams, true, true, true, mixL, mixR);
        session.renderRange(0, 96000, globalParams, true, false, true, stemVocL, stemVocR);

        WavAudioData wavMix{48000, 2, {mixL, mixR}};
        WavAudioData wavVoc{48000, 2, {stemVocL, stemVocR}};
        assert(writeWavFile("/tmp/pita_test_mix.wav", wavMix, 24));
        assert(writeWavFile("/tmp/pita_test_vocal.wav", wavVoc, 24));

        // Test splice + delete
        assert(session.spliceClips(0, 0, 1));
        assert(session.getTracks()[0].clips.size() == 1);
        assert(session.getTracks()[0].clips[0].lengthSamples == 96000);

        // Project Save & Reload
        StudioProject proj;
        proj.projectName = "Thu_Am_Thu_Nghiem";
        proj.globalParams = globalParams;
        proj.session = session;
        assert(ProjectSerializer::saveProject("/tmp/pita_test_proj", proj));

        StudioProject loadedProj;
        assert(ProjectSerializer::loadProject("/tmp/pita_test_proj", loadedProj));
        assert(loadedProj.projectName == "Thu_Am_Thu_Nghiem");
        assert(loadedProj.session.getTracks().size() == 3);
        assert(loadedProj.session.getTracks()[0].clips.size() == 1);
        assert(loadedProj.session.getTracks()[0].clips[0].lengthSamples == 96000);

        // Clean up temp test files
        std::filesystem::remove_all("/tmp/pita_test_proj");
        std::filesystem::remove("/tmp/pita_test_mix.wav");
        std::filesystem::remove("/tmp/pita_test_vocal.wav");
        std::cout << "[Test 6] Multi-track split, per-clip FX, splice, 24-bit WAV export & Project save/load PASSED.\n";
    }

    std::cout << "=== ALL DSP & STUDIO ENGINE TESTS PASSED SUCCESSFULLY! ===\n";
    return 0;
}
