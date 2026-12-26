#include "ProjectSerializer.h"
#include "../DSP/WavIo.h"
#include "../Presets/PresetManager.h"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace pita::project {

bool ProjectSerializer::saveProject(const std::string& projectFolderPath, const StudioProject& project) {
    std::error_code ec;
    fs::create_directories(fs::path(projectFolderPath) / "audio", ec);
    if (ec) return false;

    // Save global preset
    pita::presets::VocalPreset mainPreset;
    mainPreset.name = project.projectName;
    mainPreset.params = project.globalParams;
    if (!pita::presets::PresetManager::savePresetToFile(
            (fs::path(projectFolderPath) / "global_params.pitapreset").string(), mainPreset)) {
        return false;
    }

    // Save manifest + WAV clips
    std::ofstream manifest(fs::path(projectFolderPath) / "project.manifest", std::ios::binary);
    if (!manifest.is_open()) return false;

    manifest << "PITA_PROJECT_V1\n";
    manifest << "NAME=" << project.projectName << "\n";
    manifest << "SR=" << project.session.getSampleRate() << "\n";
    manifest << "BACKING=" << project.backingTrackPath << "\n";
    manifest << "VST_COUNT=" << project.vstPluginPaths.size() << "\n";
    for (const auto& vp : project.vstPluginPaths) {
        manifest << "VST=" << vp << "\n";
    }

    const auto& tracks = project.session.getTracks();
    manifest << "TRACK_COUNT=" << tracks.size() << "\n";

    for (size_t ti = 0; ti < tracks.size(); ++ti) {
        const auto& tr = tracks[ti];
        manifest << "TRACK|" << tr.name << "|" << (tr.isVocalTrack ? 1 : 0) << "|"
                 << (tr.isBackingTrack ? 1 : 0) << "|" << (tr.muted ? 1 : 0) << "|"
                 << (tr.solo ? 1 : 0) << "|" << tr.volumeDb << "|" << tr.pan << "|"
                 << tr.clips.size() << "\n";

        for (size_t ci = 0; ci < tr.clips.size(); ++ci) {
            const auto& cl = tr.clips[ci];
            const std::string wavName = "audio/t" + std::to_string(ti) + "_c" + std::to_string(ci) + ".wav";
            pita::dsp::WavAudioData wav;
            wav.sampleRate = project.session.getSampleRate();
            wav.numChannels = static_cast<int>(cl.sourceAudio.size());
            wav.channels = cl.sourceAudio;
            pita::dsp::writeWavFile((fs::path(projectFolderPath) / wavName).string(), wav, 32);

            std::string clipPresetName = "";
            if (cl.hasCustomParams) {
                clipPresetName = "audio/t" + std::to_string(ti) + "_c" + std::to_string(ci) + ".pitapreset";
                pita::presets::VocalPreset cp;
                cp.name = cl.name;
                cp.params = cl.customParams;
                pita::presets::PresetManager::savePresetToFile((fs::path(projectFolderPath) / clipPresetName).string(), cp);
            }

            manifest << "CLIP|" << cl.name << "|" << cl.startSample << "|" << cl.sourceOffset << "|"
                     << cl.lengthSamples << "|" << cl.gainDb << "|" << wavName << "|" << clipPresetName << "\n";
        }
    }

    return manifest.good();
}

bool ProjectSerializer::loadProject(const std::string& projectFolderPath, StudioProject& outProject) {
    std::ifstream manifest(fs::path(projectFolderPath) / "project.manifest", std::ios::binary);
    if (!manifest.is_open()) return false;

    std::string line;
    if (!std::getline(manifest, line) || line.find("PITA_PROJECT_V1") == std::string::npos) {
        return false;
    }

    pita::presets::VocalPreset mainPreset;
    if (pita::presets::PresetManager::loadPresetFromFile(
            (fs::path(projectFolderPath) / "global_params.pitapreset").string(), mainPreset)) {
        outProject.globalParams = mainPreset.params;
    }

    outProject.vstPluginPaths.clear();
    int sampleRate = 48000;
    std::vector<std::string> lines;
    while (std::getline(manifest, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }

    // Clear session tracks directly
    outProject.session.clear(sampleRate);
    outProject.session.getTracks().clear();

    int currentTrackIdx = -1;
    for (const auto& l : lines) {
        if (l.rfind("NAME=", 0) == 0) outProject.projectName = l.substr(5);
        else if (l.rfind("SR=", 0) == 0) {
            sampleRate = std::stoi(l.substr(3));
            outProject.session.setSampleRate(sampleRate);
        } else if (l.rfind("BACKING=", 0) == 0) outProject.backingTrackPath = l.substr(8);
        else if (l.rfind("VST=", 0) == 0) outProject.vstPluginPaths.push_back(l.substr(4));
        else if (l.rfind("TRACK|", 0) == 0) {
            std::stringstream ss(l);
            std::string tok;
            std::vector<std::string> parts;
            while (std::getline(ss, tok, '|')) parts.push_back(tok);
            if (parts.size() >= 8) {
                currentTrackIdx = outProject.session.addTrack(
                    parts[1], std::stoi(parts[2]) != 0, std::stoi(parts[3]) != 0);
                auto& tr = outProject.session.getTracks()[static_cast<size_t>(currentTrackIdx)];
                tr.muted = std::stoi(parts[4]) != 0;
                tr.solo = std::stoi(parts[5]) != 0;
                tr.volumeDb = std::stof(parts[6]);
                tr.pan = std::stof(parts[7]);
            }
        } else if (l.rfind("CLIP|", 0) == 0 && currentTrackIdx >= 0) {
            std::stringstream ss(l);
            std::string tok;
            std::vector<std::string> parts;
            while (std::getline(ss, tok, '|')) parts.push_back(tok);
            if (parts.size() >= 7) {
                pita::dsp::WavAudioData wav;
                if (pita::dsp::readWavFile((fs::path(projectFolderPath) / parts[6]).string(), wav)) {
                    int cIdx = outProject.session.addClipToTrack(
                        currentTrackIdx, parts[1], std::stoll(parts[2]), std::move(wav.channels));
                    if (cIdx >= 0) {
                        auto& cl = outProject.session.getTracks()[static_cast<size_t>(currentTrackIdx)]
                                       .clips[static_cast<size_t>(cIdx)];
                        cl.sourceOffset = std::stoll(parts[3]);
                        cl.lengthSamples = std::stoll(parts[4]);
                        cl.gainDb = std::stof(parts[5]);
                        if (parts.size() >= 8 && !parts[7].empty()) {
                            pita::presets::VocalPreset cp;
                            if (pita::presets::PresetManager::loadPresetFromFile(
                                    (fs::path(projectFolderPath) / parts[7]).string(), cp)) {
                                cl.hasCustomParams = true;
                                cl.customParams = cp.params;
                            }
                        }
                    }
                }
            }
        }
    }

    return true;
}

} // namespace pita::project
