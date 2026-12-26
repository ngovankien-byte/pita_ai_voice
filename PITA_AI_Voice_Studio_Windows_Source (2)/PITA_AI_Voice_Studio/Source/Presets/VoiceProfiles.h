#pragma once
#include "../DSP/DspTypes.h"
#include <string>
#include <vector>

namespace pita::presets {

struct VoiceProfileInfo {
    pita::dsp::AiVoiceProfileId id;
    std::string nameVi;
    std::string descriptionVi;
    pita::dsp::StudioDspParams params;
};

class VoiceProfiles {
public:
    static const std::vector<VoiceProfileInfo>& getAllProfiles();
    static pita::dsp::StudioDspParams getProfileParams(pita::dsp::AiVoiceProfileId id);
    static std::string getProfileNameVi(pita::dsp::AiVoiceProfileId id);
};

} // namespace pita::presets
