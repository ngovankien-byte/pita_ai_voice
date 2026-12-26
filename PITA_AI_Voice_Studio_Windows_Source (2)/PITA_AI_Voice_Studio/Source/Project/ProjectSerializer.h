#pragma once
#include "../Audio/MultiTrackModel.h"
#include "../DSP/DspTypes.h"
#include <string>

namespace pita::project {

struct StudioProject {
    std::string projectName = "Du_An_Moi";
    pita::dsp::StudioDspParams globalParams;
    pita::audio::MultiTrackSession session;
    std::string backingTrackPath;
    std::vector<std::string> vstPluginPaths;
};

class ProjectSerializer {
public:
    // Saves project into folder `projectFolderPath` (creates project.json + audio/*.wav)
    static bool saveProject(const std::string& projectFolderPath, const StudioProject& project);
    static bool loadProject(const std::string& projectFolderPath, StudioProject& outProject);
};

} // namespace pita::project
