#include "VstHostManager.h"

namespace pita::audio {

namespace {
class PluginEditorWindow : public juce::DocumentWindow {
public:
    PluginEditorWindow(const juce::String& name, juce::AudioProcessorEditor* editor)
        : DocumentWindow(name, juce::Colour(0xff10111a), DocumentWindow::closeButton) {
        setUsingNativeTitleBar(true);
        setContentOwned(editor, true);
        setResizable(editor->isResizable(), false);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }

    void closeButtonPressed() override {
        setVisible(false);
    }
};
} // namespace

VstHostManager::VstHostManager() {
#if JUCE_PLUGINHOST_VST3
    formatManager_.addFormat(new juce::VST3PluginFormat());
#endif
}

VstHostManager::~VstHostManager() {
    closeAllEditors();
    releaseResources();
}

void VstHostManager::prepare(double sampleRate, int maxBlockSize) {
    sampleRate_ = std::max(8000.0, sampleRate);
    blockSize_ = std::max(64, maxBlockSize);

    std::lock_guard<std::mutex> lock(slotMutex_);
    for (auto& slot : slots_) {
        if (slot.instance) {
            slot.instance->setPlayConfigDetails(2, 2, sampleRate_, blockSize_);
            slot.instance->prepareToPlay(sampleRate_, blockSize_);
        }
    }
}

void VstHostManager::releaseResources() {
    std::lock_guard<std::mutex> lock(slotMutex_);
    for (auto& slot : slots_) {
        if (slot.instance) {
            slot.instance->releaseResources();
        }
    }
}

void VstHostManager::scanVst3Plugins(const juce::File& extraDirectory) {
    for (int i = 0; i < formatManager_.getNumFormats(); ++i) {
        auto* format = formatManager_.getFormat(i);
        juce::FileSearchPath searchPath = format->getDefaultLocationsToSearch();
        if (extraDirectory.isDirectory()) {
            searchPath.addIfNotAlreadyThere(extraDirectory);
        }

        juce::PluginDirectoryScanner scanner(knownPlugins_, *format, searchPath, true, juce::File());
        juce::String pluginBeingScanned;
        while (scanner.scanNextFile(true, pluginBeingScanned)) {
            // Scanning continues synchronously or from background thread
        }
    }
}

juce::Array<juce::PluginDescription> VstHostManager::getPluginDescriptions() const {
    return knownPlugins_.getTypes();
}

bool VstHostManager::loadPluginIntoSlot(int slotIndex, const juce::PluginDescription& desc, juce::String& outError) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) {
        outError = "Slot VST không hợp lệ.";
        return false;
    }

    auto instance = formatManager_.createPluginInstance(desc, sampleRate_, blockSize_, outError);
    if (!instance) {
        if (outError.isEmpty()) outError = "Không thể khởi tạo plugin VST3.";
        return false;
    }

    instance->setPlayConfigDetails(2, 2, sampleRate_, blockSize_);
    instance->prepareToPlay(sampleRate_, blockSize_);

    std::lock_guard<std::mutex> lock(slotMutex_);
    slots_[static_cast<size_t>(slotIndex)].editorWindow.reset();
    if (slots_[static_cast<size_t>(slotIndex)].instance) {
        slots_[static_cast<size_t>(slotIndex)].instance->releaseResources();
    }
    slots_[static_cast<size_t>(slotIndex)].instance = std::move(instance);
    slots_[static_cast<size_t>(slotIndex)].description = desc;
    slots_[static_cast<size_t>(slotIndex)].bypassed = false;
    return true;
}

void VstHostManager::unloadSlot(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
    std::lock_guard<std::mutex> lock(slotMutex_);
    auto& slot = slots_[static_cast<size_t>(slotIndex)];
    slot.editorWindow.reset();
    if (slot.instance) {
        slot.instance->releaseResources();
        slot.instance.reset();
    }
    slot.description = {};
}

void VstHostManager::setSlotBypassed(int slotIndex, bool bypassed) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
    std::lock_guard<std::mutex> lock(slotMutex_);
    slots_[static_cast<size_t>(slotIndex)].bypassed = bypassed;
}

bool VstHostManager::isSlotBypassed(int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return false;
    std::lock_guard<std::mutex> lock(slotMutex_);
    return slots_[static_cast<size_t>(slotIndex)].bypassed;
}

juce::String VstHostManager::getSlotName(int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return {};
    std::lock_guard<std::mutex> lock(slotMutex_);
    const auto& slot = slots_[static_cast<size_t>(slotIndex)];
    return slot.instance ? slot.description.name : "Trống (Nhấn để thêm VST3)";
}

bool VstHostManager::hasPluginInSlot(int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return false;
    std::lock_guard<std::mutex> lock(slotMutex_);
    return slots_[static_cast<size_t>(slotIndex)].instance != nullptr;
}

void VstHostManager::openPluginEditor(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= kMaxSlots) return;
    std::lock_guard<std::mutex> lock(slotMutex_);
    auto& slot = slots_[static_cast<size_t>(slotIndex)];
    if (!slot.instance) return;

    if (slot.editorWindow) {
        slot.editorWindow->setVisible(true);
        slot.editorWindow->toFront(true);
        return;
    }

    if (slot.instance->hasEditor()) {
        if (auto* ed = slot.instance->createEditorIfNeeded()) {
            slot.editorWindow = std::make_unique<PluginEditorWindow>(
                "VST3 - " + slot.description.name, ed);
        }
    }
}

void VstHostManager::closeAllEditors() {
    std::lock_guard<std::mutex> lock(slotMutex_);
    for (auto& slot : slots_) {
        slot.editorWindow.reset();
    }
}

void VstHostManager::processStereo(juce::AudioBuffer<float>& stereoBuffer) {
    std::unique_lock<std::mutex> lock(slotMutex_, std::try_to_lock);
    if (!lock.owns_lock()) return;

    juce::MidiBuffer emptyMidi;
    for (auto& slot : slots_) {
        if (slot.instance && !slot.bypassed) {
            slot.instance->processBlock(stereoBuffer, emptyMidi);
        }
    }
}

juce::String VstHostManager::saveKnownPluginsXml() const {
    if (auto xml = knownPlugins_.createXml()) {
        return xml->toString();
    }
    return {};
}

void VstHostManager::loadKnownPluginsXml(const juce::String& xmlText) {
    if (auto xml = juce::XmlDocument::parse(xmlText)) {
        knownPlugins_.recreateFromXml(*xml);
    }
}

std::vector<std::string> VstHostManager::getLoadedPluginPaths() const {
    std::vector<std::string> out;
    std::lock_guard<std::mutex> lock(slotMutex_);
    for (const auto& slot : slots_) {
        if (slot.instance) {
            out.push_back(slot.description.fileOrIdentifier.toStdString());
        }
    }
    return out;
}

} // namespace pita::audio
