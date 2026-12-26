#include "VoiceProfiles.h"

namespace pita::presets {

using namespace pita::dsp;

const std::vector<VoiceProfileInfo>& VoiceProfiles::getAllProfiles() {
    static const std::vector<VoiceProfileInfo> kProfiles = [] {
        std::vector<VoiceProfileInfo> list;

        // 1. Giọng nam trầm
        {
            StudioDspParams p;
            p.activeProfile = AiVoiceProfileId::DeepMale;
            p.autoTune.enabled = true;
            p.autoTune.retuneSpeedMs = 35.0f;
            p.autoTune.naturalness = 0.65f;
            p.autoTune.formantShiftSemitones = -1.6f;

            p.enhancer.eqHighPassHz = 70.0f;
            p.enhancer.eqLowGainDb = 3.0f;
            p.enhancer.eqLowMidGainDb = 1.5f;
            p.enhancer.eqHighMidGainDb = 1.0f;
            p.enhancer.eqAirGainDb = 1.2f;
            p.enhancer.compThresholdDb = -19.0f;
            p.enhancer.compRatio = 3.8f;
            p.enhancer.vocalEnhancement = 0.30f;

            p.effects.reverbMode = ReverbMode::Studio;
            p.effects.reverbMix = 0.20f;
            p.effects.reverbSize = 0.50f;
            p.effects.delayMix = 0.08f;
            p.effects.bassBoostDb = 2.5f;
            p.effects.warmVoice = 0.55f;
            p.effects.deepVoice = 0.45f;
            p.effects.doublerMix = 0.12f;

            list.push_back({
                AiVoiceProfileId::DeepMale,
                "Giọng nam trầm",
                "Âm trầm ấm áp, nội lực ngực dày, rõ chữ và không bị ù nền.",
                p
            });
        }

        // 2. Giọng nam sáng
        {
            StudioDspParams p;
            p.activeProfile = AiVoiceProfileId::BrightMale;
            p.autoTune.enabled = true;
            p.autoTune.retuneSpeedMs = 24.0f;
            p.autoTune.naturalness = 0.55f;
            p.autoTune.formantShiftSemitones = 0.6f;

            p.enhancer.eqHighPassHz = 90.0f;
            p.enhancer.eqLowGainDb = -0.5f;
            p.enhancer.eqLowMidGainDb = -1.0f;
            p.enhancer.eqHighMidGainDb = 3.0f;
            p.enhancer.eqAirGainDb = 3.5f;
            p.enhancer.deEsserAmount = 0.48f;
            p.enhancer.compThresholdDb = -17.0f;
            p.enhancer.compRatio = 4.0f;
            p.enhancer.vocalEnhancement = 0.50f;

            p.effects.reverbMode = ReverbMode::Studio;
            p.effects.reverbMix = 0.22f;
            p.effects.delayMix = 0.14f;
            p.effects.trebleBoostDb = 2.0f;
            p.effects.brightVoice = 0.50f;
            p.effects.warmVoice = 0.20f;
            p.effects.doublerMix = 0.15f;

            list.push_back({
                AiVoiceProfileId::BrightMale,
                "Giọng nam sáng",
                "Thoát tiếng, bắt mic nhẹ nhàng, nổi bật dải trung cao và độ thoáng.",
                p
            });
        }

        // 3. Giọng nữ trong trẻo
        {
            StudioDspParams p;
            p.activeProfile = AiVoiceProfileId::ClearFemale;
            p.autoTune.enabled = true;
            p.autoTune.retuneSpeedMs = 22.0f;
            p.autoTune.naturalness = 0.60f;
            p.autoTune.formantShiftSemitones = 0.4f;

            p.enhancer.eqHighPassHz = 115.0f;
            p.enhancer.eqLowGainDb = -1.0f;
            p.enhancer.eqLowMidGainDb = -1.5f;
            p.enhancer.eqHighMidGainDb = 2.2f;
            p.enhancer.eqAirGainDb = 4.2f;
            p.enhancer.deEsserAmount = 0.55f;
            p.enhancer.compThresholdDb = -18.0f;
            p.enhancer.compRatio = 3.4f;
            p.enhancer.vocalEnhancement = 0.55f;

            p.effects.reverbMode = ReverbMode::Studio;
            p.effects.reverbMix = 0.25f;
            p.effects.reverbSize = 0.58f;
            p.effects.delayMix = 0.15f;
            p.effects.brightVoice = 0.60f;
            p.effects.trebleBoostDb = 2.5f;
            p.effects.chorusMix = 0.08f;

            list.push_back({
                AiVoiceProfileId::ClearFemale,
                "Giọng nữ trong trẻo",
                "Mượt mà, sáng trong tự nhiên, kiểm soát âm gió (S/Ch) tinh tế.",
                p
            });
        }

        // 4. Giọng nữ dày
        {
            StudioDspParams p;
            p.activeProfile = AiVoiceProfileId::RichFemale;
            p.autoTune.enabled = true;
            p.autoTune.retuneSpeedMs = 30.0f;
            p.autoTune.naturalness = 0.65f;
            p.autoTune.formantShiftSemitones = -0.7f;

            p.enhancer.eqHighPassHz = 85.0f;
            p.enhancer.eqLowGainDb = 2.2f;
            p.enhancer.eqLowMidGainDb = 1.8f;
            p.enhancer.eqHighMidGainDb = 1.5f;
            p.enhancer.eqAirGainDb = 2.0f;
            p.enhancer.compThresholdDb = -18.5f;
            p.enhancer.compRatio = 3.8f;
            p.enhancer.vocalEnhancement = 0.35f;

            p.effects.reverbMode = ReverbMode::Hall;
            p.effects.reverbMix = 0.24f;
            p.effects.reverbSize = 0.52f;
            p.effects.warmVoice = 0.55f;
            p.effects.bassBoostDb = 1.5f;
            p.effects.doublerMix = 0.22f;

            list.push_back({
                AiVoiceProfileId::RichFemale,
                "Giọng nữ dày",
                "Đầy đặn, giàu cảm xúc cho ballad và acoustic, hạn chế chói gắt.",
                p
            });
        }

        // 5. Giọng hát phòng thu
        {
            StudioDspParams p;
            p.activeProfile = AiVoiceProfileId::StudioVocal;
            p.autoTune.enabled = true;
            p.autoTune.retuneSpeedMs = 20.0f;
            p.autoTune.naturalness = 0.55f;

            p.enhancer.noiseReductionAmount = 0.45f;
            p.enhancer.deEsserAmount = 0.45f;
            p.enhancer.eqHighPassHz = 85.0f;
            p.enhancer.eqHighMidGainDb = 2.0f;
            p.enhancer.eqAirGainDb = 2.8f;
            p.enhancer.compThresholdDb = -17.5f;
            p.enhancer.compRatio = 4.0f;
            p.enhancer.compMakeupDb = 3.5f;
            p.enhancer.vocalEnhancement = 0.45f;

            p.effects.reverbMode = ReverbMode::Studio;
            p.effects.reverbMix = 0.20f;
            p.effects.reverbSize = 0.48f;
            p.effects.delayMix = 0.12f;
            p.effects.doublerMix = 0.14f;
            p.effects.warmVoice = 0.25f;
            p.effects.brightVoice = 0.25f;

            list.push_back({
                AiVoiceProfileId::StudioVocal,
                "Giọng hát phòng thu",
                "Chuẩn bản thu master hiện đại: cân bằng, sạch nhiễu, nén mượt.",
                p
            });
        }

        // 6. Giọng hát live
        {
            StudioDspParams p;
            p.activeProfile = AiVoiceProfileId::LiveVocal;
            p.autoTune.enabled = true;
            p.autoTune.retuneSpeedMs = 28.0f;
            p.autoTune.naturalness = 0.60f;

            p.enhancer.noiseReductionAmount = 0.62f;
            p.enhancer.deEsserAmount = 0.50f;
            p.enhancer.eqHighPassHz = 100.0f;
            p.enhancer.eqHighMidGainDb = 2.8f;
            p.enhancer.eqAirGainDb = 2.2f;
            p.enhancer.compThresholdDb = -16.0f;
            p.enhancer.compRatio = 4.5f;
            p.enhancer.compMakeupDb = 4.0f;
            p.enhancer.limiterCeilingDb = -0.5f;

            p.effects.reverbMode = ReverbMode::Hall;
            p.effects.reverbMix = 0.28f;
            p.effects.reverbSize = 0.64f;
            p.effects.echoMix = 0.14f;
            p.effects.echoTimeMs = 220.0f;
            p.effects.brightVoice = 0.35f;

            list.push_back({
                AiVoiceProfileId::LiveVocal,
                "Giọng hát live",
                "Độ trễ thấp, cắt ồn sân khấu/livestream, chống hú và chống rè.",
                p
            });
        }

        // 7. Giọng karaoke chuyên nghiệp
        {
            StudioDspParams p;
            p.activeProfile = AiVoiceProfileId::ProKaraoke;
            p.autoTune.enabled = true;
            p.autoTune.retuneSpeedMs = 26.0f;
            p.autoTune.naturalness = 0.50f;

            p.enhancer.noiseReductionAmount = 0.52f;
            p.enhancer.eqHighPassHz = 85.0f;
            p.enhancer.eqLowGainDb = 1.5f;
            p.enhancer.eqHighMidGainDb = 2.2f;
            p.enhancer.eqAirGainDb = 3.0f;
            p.enhancer.compThresholdDb = -18.0f;
            p.enhancer.compRatio = 3.6f;
            p.enhancer.compMakeupDb = 3.5f;

            p.effects.reverbMode = ReverbMode::Karaoke;
            p.effects.reverbMix = 0.38f;
            p.effects.reverbSize = 0.72f;
            p.effects.reverbDamping = 0.38f;
            p.effects.echoMix = 0.24f;
            p.effects.echoTimeMs = 260.0f;
            p.effects.echoFeedback = 0.36f;
            p.effects.delayMix = 0.20f;
            p.effects.doublerMix = 0.22f;
            p.effects.bassBoostDb = 2.0f;
            p.effects.trebleBoostDb = 2.0f;
            p.effects.warmVoice = 0.35f;

            list.push_back({
                AiVoiceProfileId::ProKaraoke,
                "Giọng karaoke chuyên nghiệp",
                "Vang mượt chuẩn dàn karaoke cao cấp, dễ hát, bay tiếng và hòa beat.",
                p
            });
        }

        return list;
    }();
    return kProfiles;
}

StudioDspParams VoiceProfiles::getProfileParams(AiVoiceProfileId id) {
    for (const auto& prof : getAllProfiles()) {
        if (prof.id == id) return prof.params;
    }
    return getAllProfiles()[4].params; // Default StudioVocal
}

std::string VoiceProfiles::getProfileNameVi(AiVoiceProfileId id) {
    for (const auto& prof : getAllProfiles()) {
        if (prof.id == id) return prof.nameVi;
    }
    return "Tùy chỉnh";
}

} // namespace pita::presets
