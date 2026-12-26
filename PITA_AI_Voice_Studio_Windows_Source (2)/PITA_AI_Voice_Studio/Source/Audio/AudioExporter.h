#pragma once
#include "MultiTrackModel.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <string>

namespace pita::audio {

enum class ExportFormat {
    Wav16Bit = 0,
    Wav24Bit,
    Wav32BitFloat,
    Mp3_128,
    Mp3_192,
    Mp3_256,
    Mp3_320
};

enum class ExportStemMode {
    FullMix = 0,         // Giọng đã xử lý + Nhạc nền
    ProcessedVocalOnly,  // Chỉ giọng hát đã xử lý AI
    DryVocalOnly         // Chỉ giọng mộc chưa xử lý
};

class AudioExporter {
public:
    static bool exportSession(const MultiTrackSession& session,
                              const pita::dsp::StudioDspParams& globalParams,
                              const juce::File& outputFile,
                              ExportFormat format,
                              ExportStemMode stemMode,
                              juce::String& outError);

    static bool exportStereoBuffersToFile(const std::vector<float>& left,
                                          const std::vector<float>& right,
                                          int sampleRate,
                                          const juce::File& outputFile,
                                          ExportFormat format,
                                          juce::String& outError);
};

} // namespace pita::audio
