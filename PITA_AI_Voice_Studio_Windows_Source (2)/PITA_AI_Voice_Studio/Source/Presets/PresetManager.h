#pragma once
#include "../DSP/DspTypes.h"
#include <string>
#include <vector>

namespace pita::presets {

struct VocalPreset {
    std::string name;
    std::string author = "PITA AI Studio";
    std::string category = "Vocal";
    pita::dsp::StudioDspParams params;
};

class PresetManager {
public:
    static std::string serializeToJson(const VocalPreset& preset);
    static bool deserializeFromJson(const std::string& jsonText, VocalPreset& outPreset);

    static bool savePresetToFile(const std::string& filePath, const VocalPreset& preset);
    static bool loadPresetFromFile(const std::string& filePath, VocalPreset& outPreset);
};

} // namespace pita::presets
