#pragma once
#include "PitaLookAndFeel.h"
#include "Waveform3DComponent.h"
#include "MultiTrackTimelineComponent.h"
#include "../Audio/PitaAudioEngine.h"
#include "../Audio/AudioExporter.h"
#include "../Presets/VoiceProfiles.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

namespace pita::ui {

class MainComponent : public juce::Component, private juce::Timer {
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void toggleTheme();
    void pushParamsToEngine();
    void syncUiFromParams();
    void applyAiProfile(pita::dsp::AiVoiceProfileId profileId);

    void buildLiveTab();
    void buildAutoTuneProcessorTab();
    void buildEffectsTab();
    void buildStudioTab();
    void buildVstDeviceTab();

    pita::audio::PitaAudioEngine audioEngine_;
    pita::dsp::StudioDspParams currentParams_;
    PitaLookAndFeel lookAndFeel_;
    PitaTheme theme_ = PitaTheme::dark();

    // Header & Global Transport
    juce::TextButton autoSoundCardBtn_{"Tự Kết Nối Sound Card"};
    juce::TextButton themeToggleBtn_{"Chế độ Sáng"};
    juce::TextButton obsModeBtn_{"OBS / Livestream"};
    juce::TextButton muteBtn_{"Tắt Mic (Mute)"};
    juce::TextButton monitorBtn_{"Nghe Kiểm Âm"};
    juce::TextButton recordBtn_{"THU ÂM (REC)"};
    juce::Label statusLabel_;

    Waveform3DComponent waveform3d_{audioEngine_};
    juce::TabbedComponent tabs_{juce::TabbedButtonBar::TabsAtTop};

    // Tab pages
    std::unique_ptr<juce::Component> liveTab_, procTab_, fxTab_, studioTab_, vstTab_;

    // --- Tab 1: Live & AI Voice Profiles ---
    std::array<juce::TextButton, 7> profileButtons_;
    juce::Label ethicsLabel_;
    juce::Slider micGainSlider_, musicGainSlider_, masterGainSlider_;
    juce::Label micGainLbl_{{}, "Mic Gain (dB)"}, musicGainLbl_{{}, "Nhạc Nền (dB)"}, masterGainLbl_{{}, "Master (dB)"};
    juce::TextButton loadBackingBtn_{"Chọn Nhạc Nền (MP3/WAV)"};
    juce::TextButton playBackingBtn_{"Phát Nhạc"};
    juce::TextButton stopBackingBtn_{"Dừng Nhạc"};
    juce::Slider backingSeekSlider_;
    juce::Label backingNameLabel_;
    juce::Label liveMetersLabel_;

    // --- Tab 2: AutoTune & Vocal Chain ---
    juce::ToggleButton atEnableBtn_{"Bật Real-time AutoTune AI"};
    juce::ComboBox atKeyBox_, atScaleBox_;
    juce::Slider atRetuneSlider_, atNaturalSlider_, atPitchSlider_, atFormantSlider_;
    juce::Label atKeyLbl_{{}, "Tone / Key"}, atScaleLbl_{{}, "Âm Giai"},
                atRetuneLbl_{{}, "Tốc độ bắt nốt (ms)"}, atNaturalLbl_{{}, "Độ tự nhiên"},
                atPitchLbl_{{}, "Pitch Shift (st)"}, atFormantLbl_{{}, "Formant Shift (st)"};

    juce::ToggleButton nrEnableBtn_{"Giảm Nhiễu (Noise Reduction)"};
    juce::Slider nrSlider_, deEssSlider_, enhanceSlider_;
    juce::Label nrLbl_{{}, "Mức lọc ồn"}, deEssLbl_{{}, "De-Esser (Cắt S/Ch)"}, enhanceLbl_{{}, "Làm Đẹp Giọng"};

    juce::ToggleButton compEnableBtn_{"Compressor"};
    juce::Slider compThreshSlider_, compRatioSlider_, compMakeupSlider_, limiterCeilSlider_;
    juce::Label compThreshLbl_{{}, "Ngưỡng Nén (dB)"}, compRatioLbl_{{}, "Tỷ Lệ (Ratio)"},
                compMakeupLbl_{{}, "Bù Âm (Makeup)"}, limiterCeilLbl_{{}, "Chống Rè Limiter (dBFS)"};

    juce::Slider eqHpSlider_, eqLowSlider_, eqLowMidSlider_, eqHighMidSlider_, eqAirSlider_;
    juce::Label eqHpLbl_{{}, "Cắt Trầm HPF (Hz)"}, eqLowLbl_{{}, "Bass (120Hz)"},
                eqLowMidLbl_{{}, "Low-Mid (380Hz)"}, eqHighMidLbl_{{}, "Presence (3.2k)"}, eqAirLbl_{{}, "Air (10.5k)"};

    // --- Tab 3: Effects & Presets ---
    juce::ComboBox revModeBox_;
    juce::Slider revMixSlider_, revSizeSlider_, revDampSlider_;
    juce::Label revModeLbl_{{}, "Kiểu Reverb"}, revMixLbl_{{}, "Reverb Mix"}, revSizeLbl_{{}, "Độ Rộng Phòng"}, revDampLbl_{{}, "Độ Ấm Vang"};

    juce::Slider echoMixSlider_, echoTimeSlider_, echoFbSlider_;
    juce::Label echoMixLbl_{{}, "Echo Mix"}, echoTimeLbl_{{}, "Echo Time (ms)"}, echoFbLbl_{{}, "Echo Lặp"};

    juce::Slider delayMixSlider_, delayTimeLSlider_, delayTimeRSlider_, delayFbSlider_;
    juce::Label delayMixLbl_{{}, "Delay Mix"}, delayLLbl_{{}, "Delay Trái (ms)"}, delayRLbl_{{}, "Delay Phải (ms)"}, delayFbLbl_{{}, "Delay Feedback"};

    juce::Slider chorusSlider_, flangerSlider_, doublerSlider_;
    juce::Label chorusLbl_{{}, "Chorus"}, flangerLbl_{{}, "Flanger"}, doublerLbl_{{}, "Vocal Doubler"};

    juce::Slider bassBoostSlider_, trebleBoostSlider_, warmSlider_, brightSlider_, deepSlider_;
    juce::Label bassBoostLbl_{{}, "Bass Boost"}, trebleBoostLbl_{{}, "Treble"}, warmLbl_{{}, "Warm Voice"},
                brightLbl_{{}, "Bright Voice"}, deepLbl_{{}, "Deep Voice"};

    juce::TextButton loadPresetBtn_{"Tải Preset (.pitapreset)"};
    juce::TextButton savePresetBtn_{"Lưu Preset Mới"};

    // --- Tab 4: Multi-Track Studio & Export ---
    MultiTrackTimelineComponent timeline_{audioEngine_};
    juce::TextButton studioPlayBtn_{"Nghe Thử Bản Phối"};
    juce::TextButton studioStopBtn_{"Dừng"};
    juce::TextButton splitClipBtn_{"Cắt Đoạn Tại Playhead"};
    juce::TextButton spliceClipBtn_{"Ghép Với Đoạn Kế"};
    juce::TextButton deleteClipBtn_{"Xóa Đoạn Chọn"};
    juce::TextButton trimClipBtn_{"Cắt Ngắn 10% Cuối"};
    juce::TextButton applyFxClipBtn_{"Áp Dụng FX Cho Đoạn Chọn"};
    juce::TextButton trackMuteBtn_{"Mute Track"};
    juce::TextButton trackSoloBtn_{"Solo Track"};
    juce::TextButton trackArmBtn_{"Arm Thu Track"};

    juce::TextButton saveProjectBtn_{"Lưu Dự Án"};
    juce::TextButton loadProjectBtn_{"Mở Dự Án"};
    juce::ComboBox exportFormatBox_, exportStemBox_;
    juce::TextButton exportBtn_{"XUẤT FILE ÂM THANH"};

    // --- Tab 5: VST3 & Audio Devices ---
    juce::TextButton scanVstBtn_{"Quét Plugin VST3"};
    juce::ComboBox vstCatalogBox_;
    std::array<juce::Label, 4> vstSlotLabels_;
    std::array<juce::TextButton, 4> vstLoadBtns_, vstEditBtns_, vstBypassBtns_, vstClearBtns_;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> deviceSelector_;

    std::unique_ptr<juce::FileChooser> activeChooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

} // namespace pita::ui
