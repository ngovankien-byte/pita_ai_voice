#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>
#include <mutex>
#include <vector>

namespace pita::audio {

struct VstSlot {
    bool bypassed = false;
    juce::PluginDescription description;
    std::unique_ptr<juce::AudioPluginInstance> instance;
    std::unique_ptr<juce::DocumentWindow> editorWindow;
};

class VstHostManager {
public:
    static constexpr int kMaxSlots = 4;

    VstHostManager();
    ~VstHostManager();

    void prepare(double sampleRate, int maxBlockSize);
    void releaseResources();

    // Scan standard Windows VST3 directories + optional extra folder
    void scanVst3Plugins(const juce::File& extraDirectory = {});
    const juce::KnownPluginList& getKnownPlugins() const noexcept { return knownPlugins_; }
    juce::Array<juce::PluginDescription> getPluginDescriptions() const;

    bool loadPluginIntoSlot(int slotIndex, const juce::PluginDescription& desc, juce::String& outError);
    void unloadSlot(int slotIndex);
    void setSlotBypassed(int slotIndex, bool bypassed);
    bool isSlotBypassed(int slotIndex) const;
    juce::String getSlotName(int slotIndex) const;
    bool hasPluginInSlot(int slotIndex) const;

    void openPluginEditor(int slotIndex);
    void closeAllEditors();

    // Process stereo vocal buffer through active VST3 chain (called on audio thread)
    void processStereo(juce::AudioBuffer<float>& stereoBuffer);

    // Save/restore VST list & slot state
    juce::String saveKnownPluginsXml() const;
    void loadKnownPluginsXml(const juce::String& xmlText);
    std::vector<std::string> getLoadedPluginPaths() const;

private:
    juce::AudioPluginFormatManager formatManager_;
    juce::KnownPluginList knownPlugins_;
    std::array<VstSlot, kMaxSlots> slots_;
    mutable std::mutex slotMutex_;

    double sampleRate_ = 48000.0;
    int blockSize_ = 512;
};

} // namespace pita::audio
