#include "MainComponent.h"
#include "../Presets/PresetManager.h"
#include "../Project/ProjectSerializer.h"
#include <cmath>

namespace pita::ui {

namespace {
void configRotary(juce::Slider& s, double minV, double maxV, double step, double initV, const juce::String& suffix = {}) {
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
    s.setRange(minV, maxV, step);
    s.setValue(initV, juce::dontSendNotification);
    if (suffix.isNotEmpty()) s.setTextValueSuffix(suffix);
}

void configLinear(juce::Slider& s, double minV, double maxV, double step, double initV, const juce::String& suffix = {}) {
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 20);
    s.setRange(minV, maxV, step);
    s.setValue(initV, juce::dontSendNotification);
    if (suffix.isNotEmpty()) s.setTextValueSuffix(suffix);
}

void styleLabel(juce::Label& l, const juce::String& text, juce::Justification j = juce::Justification::centred) {
    l.setText(text, juce::dontSendNotification);
    l.setJustificationType(j);
    l.setFont(juce::FontOptions(12.0f, juce::Font::bold));
}
} // namespace

MainComponent::MainComponent() {
    setLookAndFeel(&lookAndFeel_);
    currentParams_ = pita::presets::VoiceProfiles::getProfileParams(pita::dsp::AiVoiceProfileId::StudioVocal);

    // Header Controls
    addAndMakeVisible(autoSoundCardBtn_);
    addAndMakeVisible(themeToggleBtn_);
    addAndMakeVisible(obsModeBtn_);
    addAndMakeVisible(muteBtn_);
    addAndMakeVisible(monitorBtn_);
    addAndMakeVisible(recordBtn_);
    addAndMakeVisible(statusLabel_);

    autoSoundCardBtn_.onClick = [this] {
        juce::String msg;
        if (audioEngine_.autoDetectAndConnectSoundCard(msg)) {
            statusLabel_.setText(msg, juce::dontSendNotification);
        } else {
            statusLabel_.setText("Không tìm thấy Sound Card mới. Kiểm tra dây USB hoặc Tab Thiết Bị.", juce::dontSendNotification);
        }
    };

    obsModeBtn_.setClickingTogglesState(true);
    muteBtn_.setClickingTogglesState(true);
    monitorBtn_.setClickingTogglesState(true);
    monitorBtn_.setToggleState(true, juce::dontSendNotification);
    recordBtn_.setClickingTogglesState(true);
    recordBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff991b1b));

    themeToggleBtn_.onClick = [this] { toggleTheme(); };
    obsModeBtn_.onClick = [this] {
        currentParams_.mixer.obsLivestreamMode = obsModeBtn_.getToggleState();
        pushParamsToEngine();
        statusLabel_.setText(currentParams_.mixer.obsLivestreamMode
            ? "Đã bật chế độ phát OBS / Livestream (-1.0 dBFS Broadcast Safe)"
            : "Đã tắt chế độ OBS / Livestream", juce::dontSendNotification);
    };
    muteBtn_.onClick = [this] {
        currentParams_.mixer.micMuted = muteBtn_.getToggleState();
        pushParamsToEngine();
    };
    monitorBtn_.onClick = [this] {
        currentParams_.mixer.monitorEnabled = monitorBtn_.getToggleState();
        pushParamsToEngine();
    };
    recordBtn_.onClick = [this] {
        if (recordBtn_.getToggleState()) {
            audioEngine_.startRecording(timeline_.getSelectedTrack());
            recordBtn_.setButtonText("ĐANG THU... (NHẤN DỪNG)");
            statusLabel_.setText("Đang thu âm giọng hát trực tiếp...", juce::dontSendNotification);
        } else {
            audioEngine_.stopRecordingAndCommit();
            recordBtn_.setButtonText("THU ÂM (REC)");
            statusLabel_.setText("Đã lưu đoạn thu mới vào Phòng Thu Đa Track.", juce::dontSendNotification);
            timeline_.repaint();
        }
    };

    styleLabel(statusLabel_, "Sẵn sàng - PITA AI Voice Studio", juce::Justification::centredLeft);

    addAndMakeVisible(waveform3d_);
    addAndMakeVisible(tabs_);

    buildLiveTab();
    buildAutoTuneProcessorTab();
    buildEffectsTab();
    buildStudioTab();
    buildVstDeviceTab();

    tabs_.addTab("Hát Live & Giọng AI", theme_.bgPanel, liveTab_.get(), false);
    tabs_.addTab("AI AutoTune & Bộ Xử Lý", theme_.bgPanel, procTab_.get(), false);
    tabs_.addTab("Hiệu Ứng & Preset", theme_.bgPanel, fxTab_.get(), false);
    tabs_.addTab("Phòng Thu & Xuất File", theme_.bgPanel, studioTab_.get(), false);
    tabs_.addTab("VST3 Plugin & Thiết Bị", theme_.bgPanel, vstTab_.get(), false);

    juce::String audioWarn;
    audioEngine_.initializeAudio(audioWarn);
    if (audioWarn.isNotEmpty()) {
        statusLabel_.setText(audioWarn, juce::dontSendNotification);
    }

    syncUiFromParams();
    pushParamsToEngine();
    setSize(1240, 820);
    startTimerHz(15);
}

MainComponent::~MainComponent() {
    stopTimer();
    audioEngine_.shutdownAudio();
    setLookAndFeel(nullptr);
}

void MainComponent::toggleTheme() {
    theme_ = theme_.isDark ? PitaTheme::light() : PitaTheme::dark();
    lookAndFeel_.applyTheme(theme_);
    waveform3d_.setTheme(theme_);
    timeline_.setTheme(theme_);
    themeToggleBtn_.setButtonText(theme_.isDark ? "Chế độ Sáng" : "Chế độ Tối");
    for (int i = 0; i < tabs_.getNumTabs(); ++i) {
        tabs_.setTabBackgroundColour(i, theme_.bgPanel);
    }
    repaint();
}

void MainComponent::pushParamsToEngine() {
    audioEngine_.setParams(currentParams_);
}

void MainComponent::applyAiProfile(pita::dsp::AiVoiceProfileId profileId) {
    const auto oldMixer = currentParams_.mixer;
    currentParams_ = pita::presets::VoiceProfiles::getProfileParams(profileId);
    currentParams_.mixer.micMuted = oldMixer.micMuted;
    currentParams_.mixer.monitorEnabled = oldMixer.monitorEnabled;
    currentParams_.mixer.obsLivestreamMode = oldMixer.obsLivestreamMode;
    syncUiFromParams();
    pushParamsToEngine();
    statusLabel_.setText("Đã kích hoạt cấu hình AI: " + pita::presets::VoiceProfiles::getProfileNameVi(profileId),
                         juce::dontSendNotification);
}

void MainComponent::syncUiFromParams() {
    const auto& p = currentParams_;
    for (size_t i = 0; i < profileButtons_.size(); ++i) {
        const auto id = static_cast<pita::dsp::AiVoiceProfileId>(i + 1);
        profileButtons_[i].setToggleState(p.activeProfile == id, juce::dontSendNotification);
    }

    obsModeBtn_.setToggleState(p.mixer.obsLivestreamMode, juce::dontSendNotification);
    muteBtn_.setToggleState(p.mixer.micMuted, juce::dontSendNotification);
    monitorBtn_.setToggleState(p.mixer.monitorEnabled, juce::dontSendNotification);

    micGainSlider_.setValue(p.mixer.micGainDb, juce::dontSendNotification);
    musicGainSlider_.setValue(p.mixer.musicGainDb, juce::dontSendNotification);
    masterGainSlider_.setValue(p.mixer.masterGainDb, juce::dontSendNotification);

    atEnableBtn_.setToggleState(p.autoTune.enabled, juce::dontSendNotification);
    atKeyBox_.setSelectedId(static_cast<int>(p.autoTune.key) + 1, juce::dontSendNotification);
    atScaleBox_.setSelectedId(static_cast<int>(p.autoTune.scale) + 1, juce::dontSendNotification);
    atRetuneSlider_.setValue(p.autoTune.retuneSpeedMs, juce::dontSendNotification);
    atNaturalSlider_.setValue(p.autoTune.naturalness * 100.0f, juce::dontSendNotification);
    atPitchSlider_.setValue(p.autoTune.pitchShiftSemitones, juce::dontSendNotification);
    atFormantSlider_.setValue(p.autoTune.formantShiftSemitones, juce::dontSendNotification);

    nrEnableBtn_.setToggleState(p.enhancer.noiseReductionEnabled, juce::dontSendNotification);
    nrSlider_.setValue(p.enhancer.noiseReductionAmount * 100.0f, juce::dontSendNotification);
    deEssSlider_.setValue(p.enhancer.deEsserAmount * 100.0f, juce::dontSendNotification);
    enhanceSlider_.setValue(p.enhancer.vocalEnhancement * 100.0f, juce::dontSendNotification);

    compEnableBtn_.setToggleState(p.enhancer.compressorEnabled, juce::dontSendNotification);
    compThreshSlider_.setValue(p.enhancer.compThresholdDb, juce::dontSendNotification);
    compRatioSlider_.setValue(p.enhancer.compRatio, juce::dontSendNotification);
    compMakeupSlider_.setValue(p.enhancer.compMakeupDb, juce::dontSendNotification);
    limiterCeilSlider_.setValue(p.enhancer.limiterCeilingDb, juce::dontSendNotification);

    eqHpSlider_.setValue(p.enhancer.eqHighPassHz, juce::dontSendNotification);
    eqLowSlider_.setValue(p.enhancer.eqLowGainDb, juce::dontSendNotification);
    eqLowMidSlider_.setValue(p.enhancer.eqLowMidGainDb, juce::dontSendNotification);
    eqHighMidSlider_.setValue(p.enhancer.eqHighMidGainDb, juce::dontSendNotification);
    eqAirSlider_.setValue(p.enhancer.eqAirGainDb, juce::dontSendNotification);

    revModeBox_.setSelectedId(static_cast<int>(p.effects.reverbMode) + 1, juce::dontSendNotification);
    revMixSlider_.setValue(p.effects.reverbMix * 100.0f, juce::dontSendNotification);
    revSizeSlider_.setValue(p.effects.reverbSize * 100.0f, juce::dontSendNotification);
    revDampSlider_.setValue(p.effects.reverbDamping * 100.0f, juce::dontSendNotification);

    echoMixSlider_.setValue(p.effects.echoMix * 100.0f, juce::dontSendNotification);
    echoTimeSlider_.setValue(p.effects.echoTimeMs, juce::dontSendNotification);
    echoFbSlider_.setValue(p.effects.echoFeedback * 100.0f, juce::dontSendNotification);

    delayMixSlider_.setValue(p.effects.delayMix * 100.0f, juce::dontSendNotification);
    delayTimeLSlider_.setValue(p.effects.delayTimeLMs, juce::dontSendNotification);
    delayTimeRSlider_.setValue(p.effects.delayTimeRMs, juce::dontSendNotification);
    delayFbSlider_.setValue(p.effects.delayFeedback * 100.0f, juce::dontSendNotification);

    chorusSlider_.setValue(p.effects.chorusMix * 100.0f, juce::dontSendNotification);
    flangerSlider_.setValue(p.effects.flangerMix * 100.0f, juce::dontSendNotification);
    doublerSlider_.setValue(p.effects.doublerMix * 100.0f, juce::dontSendNotification);

    bassBoostSlider_.setValue(p.effects.bassBoostDb, juce::dontSendNotification);
    trebleBoostSlider_.setValue(p.effects.trebleBoostDb, juce::dontSendNotification);
    warmSlider_.setValue(p.effects.warmVoice * 100.0f, juce::dontSendNotification);
    brightSlider_.setValue(p.effects.brightVoice * 100.0f, juce::dontSendNotification);
    deepSlider_.setValue(p.effects.deepVoice * 100.0f, juce::dontSendNotification);
}

void MainComponent::buildLiveTab() {
    liveTab_ = std::make_unique<juce::Component>();
    const auto& profiles = pita::presets::VoiceProfiles::getAllProfiles();
    for (size_t i = 0; i < 7 && i < profiles.size(); ++i) {
        auto& btn = profileButtons_[i];
        btn.setButtonText(profiles[i].nameVi);
        btn.setTooltip(profiles[i].descriptionVi);
        btn.setClickingTogglesState(true);
        const auto pid = profiles[i].id;
        btn.onClick = [this, pid] { applyAiProfile(pid); };
        liveTab_->addAndMakeVisible(btn);
    }

    ethicsLabel_.setText("Lưu ý AI an toàn: Hệ thống tinh chỉnh âm sắc và cao độ giọng hát thời gian thực; không tự ý giả giọng người thật khi chưa được cho phép.",
                         juce::dontSendNotification);
    ethicsLabel_.setFont(juce::FontOptions(11.5f));
    liveTab_->addAndMakeVisible(ethicsLabel_);

    configRotary(micGainSlider_, -24.0, 24.0, 0.5, 0.0, " dB");
    configRotary(musicGainSlider_, -48.0, 12.0, 0.5, -3.0, " dB");
    configRotary(masterGainSlider_, -24.0, 12.0, 0.5, 0.0, " dB");

    micGainSlider_.onValueChange = [this] { currentParams_.mixer.micGainDb = static_cast<float>(micGainSlider_.getValue()); pushParamsToEngine(); };
    musicGainSlider_.onValueChange = [this] { currentParams_.mixer.musicGainDb = static_cast<float>(musicGainSlider_.getValue()); pushParamsToEngine(); };
    masterGainSlider_.onValueChange = [this] { currentParams_.mixer.masterGainDb = static_cast<float>(masterGainSlider_.getValue()); pushParamsToEngine(); };

    for (auto* c : std::initializer_list<juce::Component*>{
             &micGainSlider_, &musicGainSlider_, &masterGainSlider_,
             &micGainLbl_, &musicGainLbl_, &masterGainLbl_,
             &loadBackingBtn_, &playBackingBtn_, &stopBackingBtn_,
             &backingSeekSlider_, &backingNameLabel_, &liveMetersLabel_}) {
        liveTab_->addAndMakeVisible(c);
    }

    styleLabel(micGainLbl_, "Âm Lượng Micro");
    styleLabel(musicGainLbl_, "Âm Lượng Nhạc Nền");
    styleLabel(masterGainLbl_, "Tổng Đầu Ra (Master)");
    styleLabel(backingNameLabel_, "Chưa chọn nhạc nền (MP3 / WAV)", juce::Justification::centredLeft);
    styleLabel(liveMetersLabel_, "Vào: -96 dB | Ra: -96 dB | Nén: 0.0 dB", juce::Justification::centredLeft);

    configLinear(backingSeekSlider_, 0.0, 1.0, 0.001, 0.0);
    backingSeekSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    backingSeekSlider_.onDragEnd = [this] {
        audioEngine_.setBackingPositionSeconds(backingSeekSlider_.getValue() * audioEngine_.getBackingLengthSeconds());
    };

    loadBackingBtn_.onClick = [this] {
        activeChooser_ = std::make_unique<juce::FileChooser>(
            "Chọn file nhạc nền (MP3, WAV)", juce::File(), "*.mp3;*.wav");
        activeChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f.existsAsFile()) {
                    juce::String err;
                    if (audioEngine_.loadBackingTrack(f, err)) {
                        backingNameLabel_.setText("Nhạc nền: " + f.getFileName(), juce::dontSendNotification);
                        statusLabel_.setText("Đã tải nhạc nền: " + f.getFileName(), juce::dontSendNotification);
                        timeline_.repaint();
                    } else {
                        statusLabel_.setText(err, juce::dontSendNotification);
                    }
                }
            });
    };

    playBackingBtn_.onClick = [this] {
        const bool next = !audioEngine_.isBackingPlaying();
        audioEngine_.setTransportMode(pita::audio::EngineTransportMode::LiveMonitor);
        audioEngine_.setBackingPlaying(next);
        playBackingBtn_.setButtonText(next ? "Tạm Dừng Nhạc" : "Phát Nhạc");
    };
    stopBackingBtn_.onClick = [this] {
        audioEngine_.setBackingPlaying(false);
        audioEngine_.setBackingPositionSeconds(0.0);
        playBackingBtn_.setButtonText("Phát Nhạc");
    };
}

void MainComponent::buildAutoTuneProcessorTab() {
    procTab_ = std::make_unique<juce::Component>();

    const char* keyNames[12] = {"C (Đô)", "C# / Db", "D (Rê)", "D# / Eb", "E (Mi)", "F (Fa)",
                                "F# / Gb", "G (Sol)", "G# / Ab", "A (La)", "A# / Bb", "B (Si)"};
    for (int i = 0; i < 12; ++i) atKeyBox_.addItem(keyNames[i], i + 1);

    atScaleBox_.addItem("Chromatic (Tự do)", 1);
    atScaleBox_.addItem("Trưởng (Major)", 2);
    atScaleBox_.addItem("Thứ tự nhiên (Minor)", 3);
    atScaleBox_.addItem("Thứ hòa âm (Harmonic)", 4);
    atScaleBox_.addItem("Ngũ cung Trưởng", 5);
    atScaleBox_.addItem("Ngũ cung Thứ", 6);

    configRotary(atRetuneSlider_, 0.0, 200.0, 1.0, 25.0, " ms");
    configRotary(atNaturalSlider_, 0.0, 100.0, 1.0, 55.0, " %");
    configRotary(atPitchSlider_, -12.0, 12.0, 0.5, 0.0, " st");
    configRotary(atFormantSlider_, -12.0, 12.0, 0.2, 0.0, " st");

    configRotary(nrSlider_, 0.0, 100.0, 1.0, 45.0, " %");
    configRotary(deEssSlider_, 0.0, 100.0, 1.0, 40.0, " %");
    configRotary(enhanceSlider_, 0.0, 100.0, 1.0, 35.0, " %");

    configRotary(compThreshSlider_, -45.0, 0.0, 0.5, -18.0, " dB");
    configRotary(compRatioSlider_, 1.0, 16.0, 0.2, 3.5, ":1");
    configRotary(compMakeupSlider_, 0.0, 18.0, 0.5, 3.0, " dB");
    configRotary(limiterCeilSlider_, -6.0, -0.1, 0.1, -0.3, " dB");

    configRotary(eqHpSlider_, 20.0, 250.0, 5.0, 85.0, " Hz");
    configRotary(eqLowSlider_, -12.0, 12.0, 0.5, 0.0, " dB");
    configRotary(eqLowMidSlider_, -12.0, 12.0, 0.5, 0.0, " dB");
    configRotary(eqHighMidSlider_, -12.0, 12.0, 0.5, 1.5, " dB");
    configRotary(eqAirSlider_, -12.0, 12.0, 0.5, 2.0, " dB");

    auto bind = [this] {
        currentParams_.autoTune.enabled = atEnableBtn_.getToggleState();
        currentParams_.autoTune.key = static_cast<pita::dsp::MusicalKey>(std::max(0, atKeyBox_.getSelectedId() - 1));
        currentParams_.autoTune.scale = static_cast<pita::dsp::ScaleType>(std::max(0, atScaleBox_.getSelectedId() - 1));
        currentParams_.autoTune.retuneSpeedMs = static_cast<float>(atRetuneSlider_.getValue());
        currentParams_.autoTune.naturalness = static_cast<float>(atNaturalSlider_.getValue() * 0.01);
        currentParams_.autoTune.pitchShiftSemitones = static_cast<float>(atPitchSlider_.getValue());
        currentParams_.autoTune.formantShiftSemitones = static_cast<float>(atFormantSlider_.getValue());

        currentParams_.enhancer.noiseReductionEnabled = nrEnableBtn_.getToggleState();
        currentParams_.enhancer.noiseReductionAmount = static_cast<float>(nrSlider_.getValue() * 0.01);
        currentParams_.enhancer.deEsserAmount = static_cast<float>(deEssSlider_.getValue() * 0.01);
        currentParams_.enhancer.vocalEnhancement = static_cast<float>(enhanceSlider_.getValue() * 0.01);

        currentParams_.enhancer.compressorEnabled = compEnableBtn_.getToggleState();
        currentParams_.enhancer.compThresholdDb = static_cast<float>(compThreshSlider_.getValue());
        currentParams_.enhancer.compRatio = static_cast<float>(compRatioSlider_.getValue());
        currentParams_.enhancer.compMakeupDb = static_cast<float>(compMakeupSlider_.getValue());
        currentParams_.enhancer.limiterCeilingDb = static_cast<float>(limiterCeilSlider_.getValue());

        currentParams_.enhancer.eqHighPassHz = static_cast<float>(eqHpSlider_.getValue());
        currentParams_.enhancer.eqLowGainDb = static_cast<float>(eqLowSlider_.getValue());
        currentParams_.enhancer.eqLowMidGainDb = static_cast<float>(eqLowMidSlider_.getValue());
        currentParams_.enhancer.eqHighMidGainDb = static_cast<float>(eqHighMidSlider_.getValue());
        currentParams_.enhancer.eqAirGainDb = static_cast<float>(eqAirSlider_.getValue());

        pushParamsToEngine();
    };

    atEnableBtn_.onClick = bind;
    atKeyBox_.onChange = bind;
    atScaleBox_.onChange = bind;
    nrEnableBtn_.onClick = bind;
    compEnableBtn_.onClick = bind;
    for (auto* s : {&atRetuneSlider_, &atNaturalSlider_, &atPitchSlider_, &atFormantSlider_,
                    &nrSlider_, &deEssSlider_, &enhanceSlider_,
                    &compThreshSlider_, &compRatioSlider_, &compMakeupSlider_, &limiterCeilSlider_,
                    &eqHpSlider_, &eqLowSlider_, &eqLowMidSlider_, &eqHighMidSlider_, &eqAirSlider_}) {
        s->onValueChange = bind;
    }

    for (auto* c : std::initializer_list<juce::Component*>{
             &atEnableBtn_, &atKeyBox_, &atScaleBox_, &atKeyLbl_, &atScaleLbl_,
             &atRetuneSlider_, &atNaturalSlider_, &atPitchSlider_, &atFormantSlider_,
             &atRetuneLbl_, &atNaturalLbl_, &atPitchLbl_, &atFormantLbl_,
             &nrEnableBtn_, &nrSlider_, &deEssSlider_, &enhanceSlider_, &nrLbl_, &deEssLbl_, &enhanceLbl_,
             &compEnableBtn_, &compThreshSlider_, &compRatioSlider_, &compMakeupSlider_, &limiterCeilSlider_,
             &compThreshLbl_, &compRatioLbl_, &compMakeupLbl_, &limiterCeilLbl_,
             &eqHpSlider_, &eqLowSlider_, &eqLowMidSlider_, &eqHighMidSlider_, &eqAirSlider_,
             &eqHpLbl_, &eqLowLbl_, &eqLowMidLbl_, &eqHighMidLbl_, &eqAirLbl_}) {
        procTab_->addAndMakeVisible(c);
    }
}

void MainComponent::buildEffectsTab() {
    fxTab_ = std::make_unique<juce::Component>();

    revModeBox_.addItem("Studio Reverb (Phòng thu)", 1);
    revModeBox_.addItem("Hall Reverb (Hội trường)", 2);
    revModeBox_.addItem("Karaoke Reverb (Vang mượt)", 3);

    configRotary(revMixSlider_, 0, 100, 1, 22, " %");
    configRotary(revSizeSlider_, 0, 100, 1, 55, " %");
    configRotary(revDampSlider_, 0, 100, 1, 45, " %");

    configRotary(echoMixSlider_, 0, 100, 1, 0, " %");
    configRotary(echoTimeSlider_, 60, 800, 5, 260, " ms");
    configRotary(echoFbSlider_, 0, 85, 1, 35, " %");

    configRotary(delayMixSlider_, 0, 100, 1, 12, " %");
    configRotary(delayTimeLSlider_, 40, 1000, 5, 320, " ms");
    configRotary(delayTimeRSlider_, 40, 1000, 5, 480, " ms");
    configRotary(delayFbSlider_, 0, 85, 1, 32, " %");

    configRotary(chorusSlider_, 0, 100, 1, 0, " %");
    configRotary(flangerSlider_, 0, 100, 1, 0, " %");
    configRotary(doublerSlider_, 0, 100, 1, 15, " %");

    configRotary(bassBoostSlider_, 0, 12, 0.5, 0, " dB");
    configRotary(trebleBoostSlider_, 0, 12, 0.5, 0, " dB");
    configRotary(warmSlider_, 0, 100, 1, 25, " %");
    configRotary(brightSlider_, 0, 100, 1, 20, " %");
    configRotary(deepSlider_, 0, 100, 1, 0, " %");

    auto bind = [this] {
        auto& fx = currentParams_.effects;
        fx.reverbMode = static_cast<pita::dsp::ReverbMode>(std::max(0, revModeBox_.getSelectedId() - 1));
        fx.reverbMix = static_cast<float>(revMixSlider_.getValue() * 0.01);
        fx.reverbSize = static_cast<float>(revSizeSlider_.getValue() * 0.01);
        fx.reverbDamping = static_cast<float>(revDampSlider_.getValue() * 0.01);

        fx.echoMix = static_cast<float>(echoMixSlider_.getValue() * 0.01);
        fx.echoTimeMs = static_cast<float>(echoTimeSlider_.getValue());
        fx.echoFeedback = static_cast<float>(echoFbSlider_.getValue() * 0.01);

        fx.delayMix = static_cast<float>(delayMixSlider_.getValue() * 0.01);
        fx.delayTimeLMs = static_cast<float>(delayTimeLSlider_.getValue());
        fx.delayTimeRMs = static_cast<float>(delayTimeRSlider_.getValue());
        fx.delayFeedback = static_cast<float>(delayFbSlider_.getValue() * 0.01);

        fx.chorusMix = static_cast<float>(chorusSlider_.getValue() * 0.01);
        fx.flangerMix = static_cast<float>(flangerSlider_.getValue() * 0.01);
        fx.doublerMix = static_cast<float>(doublerSlider_.getValue() * 0.01);

        fx.bassBoostDb = static_cast<float>(bassBoostSlider_.getValue());
        fx.trebleBoostDb = static_cast<float>(trebleBoostSlider_.getValue());
        fx.warmVoice = static_cast<float>(warmSlider_.getValue() * 0.01);
        fx.brightVoice = static_cast<float>(brightSlider_.getValue() * 0.01);
        fx.deepVoice = static_cast<float>(deepSlider_.getValue() * 0.01);

        pushParamsToEngine();
    };

    revModeBox_.onChange = bind;
    for (auto* s : {&revMixSlider_, &revSizeSlider_, &revDampSlider_,
                    &echoMixSlider_, &echoTimeSlider_, &echoFbSlider_,
                    &delayMixSlider_, &delayTimeLSlider_, &delayTimeRSlider_, &delayFbSlider_,
                    &chorusSlider_, &flangerSlider_, &doublerSlider_,
                    &bassBoostSlider_, &trebleBoostSlider_, &warmSlider_, &brightSlider_, &deepSlider_}) {
        s->onValueChange = bind;
    }

    loadPresetBtn_.onClick = [this] {
        activeChooser_ = std::make_unique<juce::FileChooser>("Tải Preset Giọng Hát", juce::File(), "*.pitapreset");
        activeChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f.existsAsFile()) {
                    pita::presets::VocalPreset loaded;
                    if (pita::presets::PresetManager::loadPresetFromFile(f.getFullPathName().toStdString(), loaded)) {
                        currentParams_ = loaded.params;
                        syncUiFromParams();
                        pushParamsToEngine();
                        statusLabel_.setText("Đã tải Preset: " + juce::String(loaded.name), juce::dontSendNotification);
                    }
                }
            });
    };

    savePresetBtn_.onClick = [this] {
        activeChooser_ = std::make_unique<juce::FileChooser>("Lưu Preset Giọng Hát", juce::File(), "*.pitapreset");
        activeChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
            [this](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (f != juce::File()) {
                    pita::presets::VocalPreset vp;
                    vp.name = f.getFileNameWithoutExtension().toStdString();
                    vp.params = currentParams_;
                    if (pita::presets::PresetManager::savePresetToFile(f.getFullPathName().toStdString(), vp)) {
                        statusLabel_.setText("Đã lưu Preset: " + f.getFileName(), juce::dontSendNotification);
                    }
                }
            });
    };

    for (auto* c : std::initializer_list<juce::Component*>{
             &revModeBox_, &revModeLbl_, &revMixSlider_, &revSizeSlider_, &revDampSlider_, &revMixLbl_, &revSizeLbl_, &revDampLbl_,
             &echoMixSlider_, &echoTimeSlider_, &echoFbSlider_, &echoMixLbl_, &echoTimeLbl_, &echoFbLbl_,
             &delayMixSlider_, &delayTimeLSlider_, &delayTimeRSlider_, &delayFbSlider_, &delayMixLbl_, &delayLLbl_, &delayRLbl_, &delayFbLbl_,
             &chorusSlider_, &flangerSlider_, &doublerSlider_, &chorusLbl_, &flangerLbl_, &doublerLbl_,
             &bassBoostSlider_, &trebleBoostSlider_, &warmSlider_, &brightSlider_, &deepSlider_,
             &bassBoostLbl_, &trebleBoostLbl_, &warmLbl_, &brightLbl_, &deepLbl_,
             &loadPresetBtn_, &savePresetBtn_}) {
        fxTab_->addAndMakeVisible(c);
    }
}

void MainComponent::buildStudioTab() {
    studioTab_ = std::make_unique<juce::Component>();

    exportFormatBox_.addItem("WAV 24-bit (Phòng thu)", 1);
    exportFormatBox_.addItem("WAV 16-bit (CD)", 2);
    exportFormatBox_.addItem("WAV 32-bit Float (Master)", 3);
    exportFormatBox_.addItem("MP3 320 kbps (Chất lượng cao)", 4);
    exportFormatBox_.addItem("MP3 256 kbps", 5);
    exportFormatBox_.addItem("MP3 192 kbps", 6);
    exportFormatBox_.addItem("MP3 128 kbps", 7);
    exportFormatBox_.setSelectedId(1);

    exportStemBox_.addItem("Bản phối đầy đủ (Giọng + Nhạc)", 1);
    exportStemBox_.addItem("Chỉ giọng hát đã xử lý AI", 2);
    exportStemBox_.addItem("Chỉ giọng thu mộc (Dry)", 3);
    exportStemBox_.setSelectedId(1);

    studioPlayBtn_.onClick = [this] {
        audioEngine_.setStudioPlaying(true);
        statusLabel_.setText("Đang phát nghe thử bản phối đa track...", juce::dontSendNotification);
    };
    studioStopBtn_.onClick = [this] {
        audioEngine_.setStudioPlaying(false);
        audioEngine_.setTransportMode(pita::audio::EngineTransportMode::LiveMonitor);
    };

    splitClipBtn_.onClick = [this] {
        std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
        auto& sess = audioEngine_.getSession();
        const int64_t splitSample = static_cast<int64_t>(timeline_.getPlayheadSeconds() * sess.getSampleRate());
        if (sess.splitClipAtSample(timeline_.getSelectedTrack(), timeline_.getSelectedClip(), splitSample)) {
            statusLabel_.setText("Đã cắt đoạn thu tại Playhead.", juce::dontSendNotification);
            timeline_.repaint();
        }
    };

    spliceClipBtn_.onClick = [this] {
        std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
        auto& sess = audioEngine_.getSession();
        const int ti = timeline_.getSelectedTrack();
        const int ci = timeline_.getSelectedClip();
        if (sess.spliceClips(ti, ci, ci + 1)) {
            statusLabel_.setText("Đã ghép liền hai đoạn thu âm.", juce::dontSendNotification);
            timeline_.repaint();
        }
    };

    deleteClipBtn_.onClick = [this] {
        std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
        if (audioEngine_.getSession().deleteClip(timeline_.getSelectedTrack(), timeline_.getSelectedClip())) {
            statusLabel_.setText("Đã xóa đoạn thu đã chọn.", juce::dontSendNotification);
            timeline_.repaint();
        }
    };

    trimClipBtn_.onClick = [this] {
        std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
        auto& sess = audioEngine_.getSession();
        const int ti = timeline_.getSelectedTrack();
        const int ci = timeline_.getSelectedClip();
        if (ti >= 0 && ti < static_cast<int>(sess.getTracks().size()) &&
            ci >= 0 && ci < static_cast<int>(sess.getTracks()[static_cast<size_t>(ti)].clips.size())) {
            const auto& cl = sess.getTracks()[static_cast<size_t>(ti)].clips[static_cast<size_t>(ci)];
            sess.trimClip(ti, ci, cl.startSample, static_cast<int64_t>(cl.lengthSamples * 0.9));
            timeline_.repaint();
        }
    };

    applyFxClipBtn_.onClick = [this] {
        std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
        if (audioEngine_.getSession().setClipCustomParams(
                timeline_.getSelectedTrack(), timeline_.getSelectedClip(), currentParams_)) {
            statusLabel_.setText("Đã áp dụng cấu hình hiệu ứng hiện tại riêng cho đoạn đã chọn.", juce::dontSendNotification);
            timeline_.repaint();
        }
    };

    trackMuteBtn_.onClick = [this] {
        std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
        auto& tracks = audioEngine_.getSession().getTracks();
        int ti = timeline_.getSelectedTrack();
        if (ti >= 0 && ti < static_cast<int>(tracks.size())) {
            tracks[static_cast<size_t>(ti)].muted = !tracks[static_cast<size_t>(ti)].muted;
            timeline_.repaint();
        }
    };
    trackSoloBtn_.onClick = [this] {
        std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
        auto& tracks = audioEngine_.getSession().getTracks();
        int ti = timeline_.getSelectedTrack();
        if (ti >= 0 && ti < static_cast<int>(tracks.size())) {
            tracks[static_cast<size_t>(ti)].solo = !tracks[static_cast<size_t>(ti)].solo;
            timeline_.repaint();
        }
    };
    trackArmBtn_.onClick = [this] {
        std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
        auto& tracks = audioEngine_.getSession().getTracks();
        int ti = timeline_.getSelectedTrack();
        if (ti >= 0 && ti < static_cast<int>(tracks.size()) && tracks[static_cast<size_t>(ti)].isVocalTrack) {
            for (auto& t : tracks) t.armed = false;
            tracks[static_cast<size_t>(ti)].armed = true;
            timeline_.repaint();
        }
    };

    saveProjectBtn_.onClick = [this] {
        activeChooser_ = std::make_unique<juce::FileChooser>("Chọn thư mục lưu Dự Án PITA (.pitaproj)");
        activeChooser_->launchAsync(juce::FileBrowserComponent::saveMode,
            [this](const juce::FileChooser& fc) {
                auto dir = fc.getResult();
                if (dir != juce::File()) {
                    pita::project::StudioProject proj;
                    proj.projectName = dir.getFileName().toStdString();
                    proj.globalParams = currentParams_;
                    {
                        std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
                        proj.session = audioEngine_.getSession();
                    }
                    proj.vstPluginPaths = audioEngine_.getVstManager().getLoadedPluginPaths();
                    if (pita::project::ProjectSerializer::saveProject(dir.getFullPathName().toStdString(), proj)) {
                        statusLabel_.setText("Đã lưu dự án thành công: " + dir.getFileName(), juce::dontSendNotification);
                    }
                }
            });
    };

    loadProjectBtn_.onClick = [this] {
        activeChooser_ = std::make_unique<juce::FileChooser>("Chọn thư mục Dự Án PITA (.pitaproj)");
        activeChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& fc) {
                auto dir = fc.getResult();
                if (dir.isDirectory()) {
                    pita::project::StudioProject proj;
                    if (pita::project::ProjectSerializer::loadProject(dir.getFullPathName().toStdString(), proj)) {
                        currentParams_ = proj.globalParams;
                        {
                            std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
                            audioEngine_.getSession() = std::move(proj.session);
                        }
                        syncUiFromParams();
                        pushParamsToEngine();
                        timeline_.repaint();
                        statusLabel_.setText("Đã mở dự án: " + juce::String(proj.projectName), juce::dontSendNotification);
                    }
                }
            });
    };

    exportBtn_.onClick = [this] {
        const int fmtId = exportFormatBox_.getSelectedId();
        const bool isMp3 = (fmtId >= 4);
        activeChooser_ = std::make_unique<juce::FileChooser>(
            "Xuất Bản Thu Chất Lượng Phòng Thu", juce::File(), isMp3 ? "*.mp3" : "*.wav");
        activeChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
            [this, fmtId](const juce::FileChooser& fc) {
                auto outFile = fc.getResult();
                if (outFile == juce::File()) return;

                pita::audio::ExportFormat fmt = pita::audio::ExportFormat::Wav24Bit;
                switch (fmtId) {
                    case 1: fmt = pita::audio::ExportFormat::Wav24Bit; break;
                    case 2: fmt = pita::audio::ExportFormat::Wav16Bit; break;
                    case 3: fmt = pita::audio::ExportFormat::Wav32BitFloat; break;
                    case 4: fmt = pita::audio::ExportFormat::Mp3_320; break;
                    case 5: fmt = pita::audio::ExportFormat::Mp3_256; break;
                    case 6: fmt = pita::audio::ExportFormat::Mp3_192; break;
                    default: fmt = pita::audio::ExportFormat::Mp3_128; break;
                }

                const int stemId = exportStemBox_.getSelectedId();
                auto stem = pita::audio::ExportStemMode::FullMix;
                if (stemId == 2) stem = pita::audio::ExportStemMode::ProcessedVocalOnly;
                else if (stemId == 3) stem = pita::audio::ExportStemMode::DryVocalOnly;

                juce::String err;
                bool ok = false;
                {
                    std::lock_guard<std::mutex> lock(audioEngine_.getSessionMutex());
                    ok = pita::audio::AudioExporter::exportSession(
                        audioEngine_.getSession(), currentParams_, outFile, fmt, stem, err);
                }
                statusLabel_.setText(ok ? ("Xuất file thành công: " + outFile.getFileName()) : ("Lỗi xuất file: " + err),
                                     juce::dontSendNotification);
            });
    };

    for (auto* c : std::initializer_list<juce::Component*>{
             &timeline_, &studioPlayBtn_, &studioStopBtn_,
             &splitClipBtn_, &spliceClipBtn_, &deleteClipBtn_, &trimClipBtn_, &applyFxClipBtn_,
             &trackMuteBtn_, &trackSoloBtn_, &trackArmBtn_,
             &saveProjectBtn_, &loadProjectBtn_, &exportFormatBox_, &exportStemBox_, &exportBtn_}) {
        studioTab_->addAndMakeVisible(c);
    }
}

void MainComponent::buildVstDeviceTab() {
    vstTab_ = std::make_unique<juce::Component>();

    vstTab_->addAndMakeVisible(scanVstBtn_);
    vstTab_->addAndMakeVisible(vstCatalogBox_);

    scanVstBtn_.onClick = [this] {
        audioEngine_.getVstManager().scanVst3Plugins();
        vstCatalogBox_.clear();
        const auto list = audioEngine_.getVstManager().getPluginDescriptions();
        for (int i = 0; i < list.size(); ++i) {
            vstCatalogBox_.addItem(list[i].name + " (" + list[i].manufacturerName + ")", i + 1);
        }
        if (list.size() > 0) vstCatalogBox_.setSelectedId(1);
        statusLabel_.setText("Đã quét thấy " + juce::String(list.size()) + " plugin VST3.", juce::dontSendNotification);
    };

    for (int i = 0; i < 4; ++i) {
        styleLabel(vstSlotLabels_[static_cast<size_t>(i)], "Slot " + juce::String(i + 1) + ": Trống", juce::Justification::centredLeft);
        vstLoadBtns_[static_cast<size_t>(i)].setButtonText("Nạp VST3");
        vstEditBtns_[static_cast<size_t>(i)].setButtonText("Mở Giao Diện");
        vstBypassBtns_[static_cast<size_t>(i)].setButtonText("Bypass");
        vstBypassBtns_[static_cast<size_t>(i)].setClickingTogglesState(true);
        vstClearBtns_[static_cast<size_t>(i)].setButtonText("Gỡ");

        vstLoadBtns_[static_cast<size_t>(i)].onClick = [this, i] {
            const int sel = vstCatalogBox_.getSelectedId() - 1;
            const auto list = audioEngine_.getVstManager().getPluginDescriptions();
            if (sel >= 0 && sel < list.size()) {
                juce::String err;
                if (audioEngine_.getVstManager().loadPluginIntoSlot(i, list[sel], err)) {
                    vstSlotLabels_[static_cast<size_t>(i)].setText(
                        "Slot " + juce::String(i + 1) + ": " + list[sel].name, juce::dontSendNotification);
                    statusLabel_.setText("Đã nạp VST3: " + list[sel].name, juce::dontSendNotification);
                } else {
                    statusLabel_.setText("Lỗi nạp VST3: " + err, juce::dontSendNotification);
                }
            }
        };
        vstEditBtns_[static_cast<size_t>(i)].onClick = [this, i] {
            audioEngine_.getVstManager().openPluginEditor(i);
        };
        vstBypassBtns_[static_cast<size_t>(i)].onClick = [this, i] {
            audioEngine_.getVstManager().setSlotBypassed(i, vstBypassBtns_[static_cast<size_t>(i)].getToggleState());
        };
        vstClearBtns_[static_cast<size_t>(i)].onClick = [this, i] {
            audioEngine_.getVstManager().unloadSlot(i);
            vstSlotLabels_[static_cast<size_t>(i)].setText("Slot " + juce::String(i + 1) + ": Trống", juce::dontSendNotification);
        };

        vstTab_->addAndMakeVisible(vstSlotLabels_[static_cast<size_t>(i)]);
        vstTab_->addAndMakeVisible(vstLoadBtns_[static_cast<size_t>(i)]);
        vstTab_->addAndMakeVisible(vstEditBtns_[static_cast<size_t>(i)]);
        vstTab_->addAndMakeVisible(vstBypassBtns_[static_cast<size_t>(i)]);
        vstTab_->addAndMakeVisible(vstClearBtns_[static_cast<size_t>(i)]);
    }

    deviceSelector_ = std::make_unique<juce::AudioDeviceSelectorComponent>(
        audioEngine_.getDeviceManager(), 0, 2, 2, 2, false, false, true, false);
    vstTab_->addAndMakeVisible(deviceSelector_.get());
}

void MainComponent::timerCallback() {
    const auto tel = audioEngine_.getTelemetry();
    liveMetersLabel_.setText(
        "Micro Vào: " + juce::String(tel.inputPeakDb, 1) + " dBFS   |   "
        "Đầu Ra: " + juce::String(tel.outputPeakDb, 1) + " dBFS   |   "
        "Nén (GR): -" + juce::String(tel.compGainReductionDb, 1) + " dB   |   "
        "Limiter: -" + juce::String(tel.limiterReductionDb, 1) + " dB",
        juce::dontSendNotification);

    const double len = audioEngine_.getBackingLengthSeconds();
    if (len > 0.01 && !backingSeekSlider_.isMouseButtonDown()) {
        backingSeekSlider_.setValue(audioEngine_.getBackingPositionSeconds() / len, juce::dontSendNotification);
    }

    const juce::String devErr = audioEngine_.getLastDeviceError();
    if (devErr.isNotEmpty()) {
        statusLabel_.setText("Cảnh báo thiết bị: " + devErr, juce::dontSendNotification);
    } else if (!recordBtn_.getToggleState() && !audioEngine_.isStudioPlaying()) {
        // Giữ thông báo tuyến Sound Card rõ ràng ở thanh trạng thái
        if (statusLabel_.getText().startsWith("Sẵn sàng")) {
            statusLabel_.setText(audioEngine_.getActiveAudioRouteSummary(), juce::dontSendNotification);
        }
    }
}

void MainComponent::paint(juce::Graphics& g) {
    g.fillAll(theme_.bgRoot);

    // Top Header Bar + PITA Brand Logo
    auto header = getLocalBounds().removeFromTop(62).toFloat();
    g.setColour(theme_.bgPanel);
    g.fillRect(header);
    g.setColour(theme_.borderSubtle);
    g.drawLine(0.0f, header.getBottom(), header.getRight(), header.getBottom(), 1.2f);

    PitaLookAndFeel::drawPitaLogo(g, header.reduced(14.0f, 8.0f).removeFromLeft(368.0f), theme_);
}

void MainComponent::resized() {
    auto area = getLocalBounds();
    auto header = area.removeFromTop(62).reduced(14, 12);
    header.removeFromLeft(380);

    themeToggleBtn_.setBounds(header.removeFromRight(96));
    header.removeFromRight(6);
    obsModeBtn_.setBounds(header.removeFromRight(118));
    header.removeFromRight(6);
    recordBtn_.setBounds(header.removeFromRight(124));
    header.removeFromRight(6);
    monitorBtn_.setBounds(header.removeFromRight(104));
    header.removeFromRight(6);
    muteBtn_.setBounds(header.removeFromRight(98));
    header.removeFromRight(6);
    autoSoundCardBtn_.setBounds(header.removeFromRight(142));

    auto mainBody = area.reduced(12, 8);
    waveform3d_.setBounds(mainBody.removeFromTop(168));
    mainBody.removeFromTop(8);
    statusLabel_.setBounds(mainBody.removeFromBottom(24));
    mainBody.removeFromBottom(4);
    tabs_.setBounds(mainBody);

    // Tab 1 Layout
    if (liveTab_) {
        auto r = liveTab_->getLocalBounds().reduced(14);
        auto topProfiles = r.removeFromTop(96);
        const int btnW = topProfiles.getWidth() / 4;
        for (int i = 0; i < 4; ++i) {
            profileButtons_[static_cast<size_t>(i)].setBounds(
                topProfiles.getX() + i * btnW + 4, topProfiles.getY() + 4, btnW - 8, 38);
        }
        for (int i = 4; i < 7; ++i) {
            profileButtons_[static_cast<size_t>(i)].setBounds(
                topProfiles.getX() + (i - 4) * btnW + 4, topProfiles.getY() + 48, btnW - 8, 38);
        }
        ethicsLabel_.setBounds(r.removeFromTop(24));
        r.removeFromTop(8);

        auto mixerRow = r.removeFromTop(148);
        const int colW = mixerRow.getWidth() / 3;
        auto c1 = mixerRow.removeFromLeft(colW).reduced(8, 0);
        micGainLbl_.setBounds(c1.removeFromTop(20));
        micGainSlider_.setBounds(c1);

        auto c2 = mixerRow.removeFromLeft(colW).reduced(8, 0);
        musicGainLbl_.setBounds(c2.removeFromTop(20));
        musicGainSlider_.setBounds(c2);

        auto c3 = mixerRow.reduced(8, 0);
        masterGainLbl_.setBounds(c3.removeFromTop(20));
        masterGainSlider_.setBounds(c3);

        r.removeFromTop(12);
        auto backRow = r.removeFromTop(38);
        loadBackingBtn_.setBounds(backRow.removeFromLeft(210));
        backRow.removeFromLeft(8);
        playBackingBtn_.setBounds(backRow.removeFromLeft(130));
        backRow.removeFromLeft(8);
        stopBackingBtn_.setBounds(backRow.removeFromLeft(110));
        backRow.removeFromLeft(12);
        backingNameLabel_.setBounds(backRow);

        r.removeFromTop(8);
        backingSeekSlider_.setBounds(r.removeFromTop(26));
        r.removeFromTop(8);
        liveMetersLabel_.setBounds(r.removeFromTop(28));
    }

    // Tab 2 Layout (AutoTune + Enhancer + EQ)
    if (procTab_) {
        auto r = procTab_->getLocalBounds().reduced(12);
        auto row1 = r.removeFromTop(135);
        auto atTop = row1.removeFromLeft(250);
        atEnableBtn_.setBounds(atTop.removeFromTop(30));
        atKeyLbl_.setBounds(atTop.removeFromTop(18));
        atKeyBox_.setBounds(atTop.removeFromTop(28));
        atScaleLbl_.setBounds(atTop.removeFromTop(18));
        atScaleBox_.setBounds(atTop.removeFromTop(28));

        auto placeRotary = [](juce::Rectangle<int> box, juce::Label& lbl, juce::Slider& s) {
            lbl.setBounds(box.removeFromTop(18));
            s.setBounds(box);
        };

        const int kw = row1.getWidth() / 4;
        placeRotary(row1.removeFromLeft(kw).reduced(4), atRetuneLbl_, atRetuneSlider_);
        placeRotary(row1.removeFromLeft(kw).reduced(4), atNaturalLbl_, atNaturalSlider_);
        placeRotary(row1.removeFromLeft(kw).reduced(4), atPitchLbl_, atPitchSlider_);
        placeRotary(row1.reduced(4), atFormantLbl_, atFormantSlider_);

        r.removeFromTop(8);
        auto row2 = r.removeFromTop(130);
        auto nrCol = row2.removeFromLeft(250);
        nrEnableBtn_.setBounds(nrCol.removeFromTop(32));
        compEnableBtn_.setBounds(nrCol.removeFromTop(32));

        const int ew = row2.getWidth() / 7;
        placeRotary(row2.removeFromLeft(ew).reduced(2), nrLbl_, nrSlider_);
        placeRotary(row2.removeFromLeft(ew).reduced(2), deEssLbl_, deEssSlider_);
        placeRotary(row2.removeFromLeft(ew).reduced(2), enhanceLbl_, enhanceSlider_);
        placeRotary(row2.removeFromLeft(ew).reduced(2), compThreshLbl_, compThreshSlider_);
        placeRotary(row2.removeFromLeft(ew).reduced(2), compRatioLbl_, compRatioSlider_);
        placeRotary(row2.removeFromLeft(ew).reduced(2), compMakeupLbl_, compMakeupSlider_);
        placeRotary(row2.reduced(2), limiterCeilLbl_, limiterCeilSlider_);

        r.removeFromTop(8);
        auto row3 = r.removeFromTop(125);
        const int eqW = row3.getWidth() / 5;
        placeRotary(row3.removeFromLeft(eqW).reduced(4), eqHpLbl_, eqHpSlider_);
        placeRotary(row3.removeFromLeft(eqW).reduced(4), eqLowLbl_, eqLowSlider_);
        placeRotary(row3.removeFromLeft(eqW).reduced(4), eqLowMidLbl_, eqLowMidSlider_);
        placeRotary(row3.removeFromLeft(eqW).reduced(4), eqHighMidLbl_, eqHighMidSlider_);
        placeRotary(row3.reduced(4), eqAirLbl_, eqAirSlider_);
    }

    // Tab 3 Layout (Effects & Presets)
    if (fxTab_) {
        auto r = fxTab_->getLocalBounds().reduced(12);
        auto placeRotary = [](juce::Rectangle<int> box, juce::Label& lbl, juce::Slider& s) {
            lbl.setBounds(box.removeFromTop(18));
            s.setBounds(box);
        };

        auto row1 = r.removeFromTop(130);
        auto revHdr = row1.removeFromLeft(230).reduced(4);
        revModeLbl_.setBounds(revHdr.removeFromTop(20));
        revModeBox_.setBounds(revHdr.removeFromTop(30));
        revHdr.removeFromTop(10);
        loadPresetBtn_.setBounds(revHdr.removeFromTop(28));
        revHdr.removeFromTop(6);
        savePresetBtn_.setBounds(revHdr.removeFromTop(28));

        const int w1 = row1.getWidth() / 6;
        placeRotary(row1.removeFromLeft(w1).reduced(3), revMixLbl_, revMixSlider_);
        placeRotary(row1.removeFromLeft(w1).reduced(3), revSizeLbl_, revSizeSlider_);
        placeRotary(row1.removeFromLeft(w1).reduced(3), revDampLbl_, revDampSlider_);
        placeRotary(row1.removeFromLeft(w1).reduced(3), echoMixLbl_, echoMixSlider_);
        placeRotary(row1.removeFromLeft(w1).reduced(3), echoTimeLbl_, echoTimeSlider_);
        placeRotary(row1.reduced(3), echoFbLbl_, echoFbSlider_);

        r.removeFromTop(8);
        auto row2 = r.removeFromTop(125);
        const int w2 = row2.getWidth() / 7;
        placeRotary(row2.removeFromLeft(w2).reduced(3), delayMixLbl_, delayMixSlider_);
        placeRotary(row2.removeFromLeft(w2).reduced(3), delayLLbl_, delayTimeLSlider_);
        placeRotary(row2.removeFromLeft(w2).reduced(3), delayRLbl_, delayTimeRSlider_);
        placeRotary(row2.removeFromLeft(w2).reduced(3), delayFbLbl_, delayFbSlider_);
        placeRotary(row2.removeFromLeft(w2).reduced(3), chorusLbl_, chorusSlider_);
        placeRotary(row2.removeFromLeft(w2).reduced(3), flangerLbl_, flangerSlider_);
        placeRotary(row2.reduced(3), doublerLbl_, doublerSlider_);

        r.removeFromTop(8);
        auto row3 = r.removeFromTop(125);
        const int w3 = row3.getWidth() / 5;
        placeRotary(row3.removeFromLeft(w3).reduced(4), bassBoostLbl_, bassBoostSlider_);
        placeRotary(row3.removeFromLeft(w3).reduced(4), trebleBoostLbl_, trebleBoostSlider_);
        placeRotary(row3.removeFromLeft(w3).reduced(4), warmLbl_, warmSlider_);
        placeRotary(row3.removeFromLeft(w3).reduced(4), brightLbl_, brightSlider_);
        placeRotary(row3.reduced(4), deepLbl_, deepSlider_);
    }

    // Tab 4 Layout (Multi-Track Studio & Export)
    if (studioTab_) {
        auto r = studioTab_->getLocalBounds().reduced(10);
        auto bar1 = r.removeFromTop(34);
        for (auto* b : {&studioPlayBtn_, &studioStopBtn_, &splitClipBtn_, &spliceClipBtn_,
                        &deleteClipBtn_, &trimClipBtn_, &applyFxClipBtn_}) {
            b->setBounds(bar1.removeFromLeft(152).reduced(3, 0));
        }
        r.removeFromTop(6);

        auto barBottom = r.removeFromBottom(36);
        saveProjectBtn_.setBounds(barBottom.removeFromLeft(110).reduced(2, 0));
        loadProjectBtn_.setBounds(barBottom.removeFromLeft(110).reduced(2, 0));
        trackMuteBtn_.setBounds(barBottom.removeFromLeft(95).reduced(2, 0));
        trackSoloBtn_.setBounds(barBottom.removeFromLeft(95).reduced(2, 0));
        trackArmBtn_.setBounds(barBottom.removeFromLeft(108).reduced(2, 0));
        exportBtn_.setBounds(barBottom.removeFromRight(170).reduced(2, 0));
        exportStemBox_.setBounds(barBottom.removeFromRight(220).reduced(4, 0));
        exportFormatBox_.setBounds(barBottom.removeFromRight(210).reduced(4, 0));

        r.removeFromBottom(6);
        timeline_.setBounds(r);
    }

    // Tab 5 Layout (VST3 + Device Selector)
    if (vstTab_) {
        auto r = vstTab_->getLocalBounds().reduced(10);
        auto leftVst = r.removeFromLeft(r.getWidth() / 2).reduced(6, 0);
        auto topScan = leftVst.removeFromTop(34);
        scanVstBtn_.setBounds(topScan.removeFromLeft(155));
        topScan.removeFromLeft(8);
        vstCatalogBox_.setBounds(topScan);
        leftVst.removeFromTop(10);

        for (int i = 0; i < 4; ++i) {
            auto row = leftVst.removeFromTop(42);
            vstSlotLabels_[static_cast<size_t>(i)].setBounds(row.removeFromLeft(210));
            vstLoadBtns_[static_cast<size_t>(i)].setBounds(row.removeFromLeft(82).reduced(2));
            vstEditBtns_[static_cast<size_t>(i)].setBounds(row.removeFromLeft(105).reduced(2));
            vstBypassBtns_[static_cast<size_t>(i)].setBounds(row.removeFromLeft(72).reduced(2));
            vstClearBtns_[static_cast<size_t>(i)].setBounds(row.removeFromLeft(50).reduced(2));
            leftVst.removeFromTop(6);
        }

        if (deviceSelector_) {
            deviceSelector_->setBounds(r.reduced(6, 0));
        }
    }
}

} // namespace pita::ui
