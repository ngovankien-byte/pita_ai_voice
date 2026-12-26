#include "PresetManager.h"
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace pita::presets {

using namespace pita::dsp;

namespace {

std::string escapeJson(const std::string& s) {
    std::ostringstream oss;
    for (unsigned char c : s) {
        if (c == '"') oss << "\\\"";
        else if (c == '\\') oss << "\\\\";
        else if (c == '\n') oss << "\\n";
        else if (c == '\r') oss << "\\r";
        else if (c == '\t') oss << "\\t";
        else oss << static_cast<char>(c);
    }
    return oss.str();
}

bool findJsonValue(const std::string& json, const std::string& key, std::string& outRaw) {
    const std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return false;
    pos++;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n' || json[pos] == '\r')) {
        pos++;
    }
    if (pos >= json.size()) return false;

    if (json[pos] == '"') {
        size_t end = pos + 1;
        std::string unescaped;
        while (end < json.size()) {
            if (json[end] == '\\' && end + 1 < json.size()) {
                char nxt = json[end + 1];
                if (nxt == 'n') unescaped.push_back('\n');
                else if (nxt == 'r') unescaped.push_back('\r');
                else if (nxt == 't') unescaped.push_back('\t');
                else unescaped.push_back(nxt);
                end += 2;
            } else if (json[end] == '"') {
                outRaw = unescaped;
                return true;
            } else {
                unescaped.push_back(json[end]);
                end++;
            }
        }
        return false;
    }

    size_t end = pos;
    while (end < json.size() && json[end] != ',' && json[end] != '}' && json[end] != '\n' && json[end] != '\r') {
        end++;
    }
    outRaw = json.substr(pos, end - pos);
    while (!outRaw.empty() && (outRaw.back() == ' ' || outRaw.back() == '\t')) outRaw.pop_back();
    return !outRaw.empty();
}

float getFloat(const std::string& json, const std::string& key, float fallback) {
    std::string raw;
    if (!findJsonValue(json, key, raw)) return fallback;
    char* endPtr = nullptr;
    float v = std::strtof(raw.c_str(), &endPtr);
    return (endPtr != raw.c_str()) ? v : fallback;
}

int getInt(const std::string& json, const std::string& key, int fallback) {
    std::string raw;
    if (!findJsonValue(json, key, raw)) return fallback;
    char* endPtr = nullptr;
    long v = std::strtol(raw.c_str(), &endPtr, 10);
    return (endPtr != raw.c_str()) ? static_cast<int>(v) : fallback;
}

bool getBool(const std::string& json, const std::string& key, bool fallback) {
    std::string raw;
    if (!findJsonValue(json, key, raw)) return fallback;
    if (raw == "true") return true;
    if (raw == "false") return false;
    return fallback;
}

} // namespace

std::string PresetManager::serializeToJson(const VocalPreset& preset) {
    const auto& p = preset.params;
    std::ostringstream o;
    o << std::fixed << std::setprecision(4);
    o << "{\n";
    o << "  \"format\": \"PITA_AI_VOICE_PRESET_V1\",\n";
    o << "  \"name\": \"" << escapeJson(preset.name) << "\",\n";
    o << "  \"author\": \"" << escapeJson(preset.author) << "\",\n";
    o << "  \"category\": \"" << escapeJson(preset.category) << "\",\n";
    o << "  \"activeProfile\": " << static_cast<int>(p.activeProfile) << ",\n";

    o << "  \"autoTuneEnabled\": " << (p.autoTune.enabled ? "true" : "false") << ",\n";
    o << "  \"autoTuneKey\": " << static_cast<int>(p.autoTune.key) << ",\n";
    o << "  \"autoTuneScale\": " << static_cast<int>(p.autoTune.scale) << ",\n";
    o << "  \"retuneSpeedMs\": " << p.autoTune.retuneSpeedMs << ",\n";
    o << "  \"naturalness\": " << p.autoTune.naturalness << ",\n";
    o << "  \"pitchShiftSemitones\": " << p.autoTune.pitchShiftSemitones << ",\n";
    o << "  \"formantShiftSemitones\": " << p.autoTune.formantShiftSemitones << ",\n";

    o << "  \"noiseReductionEnabled\": " << (p.enhancer.noiseReductionEnabled ? "true" : "false") << ",\n";
    o << "  \"noiseReductionAmount\": " << p.enhancer.noiseReductionAmount << ",\n";
    o << "  \"deEsserEnabled\": " << (p.enhancer.deEsserEnabled ? "true" : "false") << ",\n";
    o << "  \"deEsserAmount\": " << p.enhancer.deEsserAmount << ",\n";
    o << "  \"compressorEnabled\": " << (p.enhancer.compressorEnabled ? "true" : "false") << ",\n";
    o << "  \"compThresholdDb\": " << p.enhancer.compThresholdDb << ",\n";
    o << "  \"compRatio\": " << p.enhancer.compRatio << ",\n";
    o << "  \"compAttackMs\": " << p.enhancer.compAttackMs << ",\n";
    o << "  \"compReleaseMs\": " << p.enhancer.compReleaseMs << ",\n";
    o << "  \"compMakeupDb\": " << p.enhancer.compMakeupDb << ",\n";
    o << "  \"eqEnabled\": " << (p.enhancer.eqEnabled ? "true" : "false") << ",\n";
    o << "  \"eqHighPassHz\": " << p.enhancer.eqHighPassHz << ",\n";
    o << "  \"eqLowGainDb\": " << p.enhancer.eqLowGainDb << ",\n";
    o << "  \"eqLowMidGainDb\": " << p.enhancer.eqLowMidGainDb << ",\n";
    o << "  \"eqHighMidGainDb\": " << p.enhancer.eqHighMidGainDb << ",\n";
    o << "  \"eqAirGainDb\": " << p.enhancer.eqAirGainDb << ",\n";
    o << "  \"vocalEnhancement\": " << p.enhancer.vocalEnhancement << ",\n";
    o << "  \"limiterEnabled\": " << (p.enhancer.limiterEnabled ? "true" : "false") << ",\n";
    o << "  \"limiterCeilingDb\": " << p.enhancer.limiterCeilingDb << ",\n";

    o << "  \"echoMix\": " << p.effects.echoMix << ",\n";
    o << "  \"echoTimeMs\": " << p.effects.echoTimeMs << ",\n";
    o << "  \"echoFeedback\": " << p.effects.echoFeedback << ",\n";
    o << "  \"delayMix\": " << p.effects.delayMix << ",\n";
    o << "  \"delayTimeLMs\": " << p.effects.delayTimeLMs << ",\n";
    o << "  \"delayTimeRMs\": " << p.effects.delayTimeRMs << ",\n";
    o << "  \"delayFeedback\": " << p.effects.delayFeedback << ",\n";
    o << "  \"reverbMode\": " << static_cast<int>(p.effects.reverbMode) << ",\n";
    o << "  \"reverbMix\": " << p.effects.reverbMix << ",\n";
    o << "  \"reverbSize\": " << p.effects.reverbSize << ",\n";
    o << "  \"reverbDamping\": " << p.effects.reverbDamping << ",\n";
    o << "  \"chorusMix\": " << p.effects.chorusMix << ",\n";
    o << "  \"chorusRateHz\": " << p.effects.chorusRateHz << ",\n";
    o << "  \"chorusDepth\": " << p.effects.chorusDepth << ",\n";
    o << "  \"flangerMix\": " << p.effects.flangerMix << ",\n";
    o << "  \"flangerRateHz\": " << p.effects.flangerRateHz << ",\n";
    o << "  \"doublerMix\": " << p.effects.doublerMix << ",\n";
    o << "  \"bassBoostDb\": " << p.effects.bassBoostDb << ",\n";
    o << "  \"trebleBoostDb\": " << p.effects.trebleBoostDb << ",\n";
    o << "  \"warmVoice\": " << p.effects.warmVoice << ",\n";
    o << "  \"brightVoice\": " << p.effects.brightVoice << ",\n";
    o << "  \"deepVoice\": " << p.effects.deepVoice << ",\n";

    o << "  \"micGainDb\": " << p.mixer.micGainDb << ",\n";
    o << "  \"musicGainDb\": " << p.mixer.musicGainDb << ",\n";
    o << "  \"masterGainDb\": " << p.mixer.masterGainDb << ",\n";
    o << "  \"obsLivestreamMode\": " << (p.mixer.obsLivestreamMode ? "true" : "false") << "\n";
    o << "}\n";
    return o.str();
}

bool PresetManager::deserializeFromJson(const std::string& json, VocalPreset& outPreset) {
    if (json.find("PITA_AI_VOICE_PRESET_V1") == std::string::npos) return false;

    findJsonValue(json, "name", outPreset.name);
    findJsonValue(json, "author", outPreset.author);
    findJsonValue(json, "category", outPreset.category);

    auto& p = outPreset.params;
    p.activeProfile = static_cast<AiVoiceProfileId>(getInt(json, "activeProfile", 0));

    p.autoTune.enabled = getBool(json, "autoTuneEnabled", p.autoTune.enabled);
    p.autoTune.key = static_cast<MusicalKey>(getInt(json, "autoTuneKey", 0));
    p.autoTune.scale = static_cast<ScaleType>(getInt(json, "autoTuneScale", 1));
    p.autoTune.retuneSpeedMs = getFloat(json, "retuneSpeedMs", p.autoTune.retuneSpeedMs);
    p.autoTune.naturalness = getFloat(json, "naturalness", p.autoTune.naturalness);
    p.autoTune.pitchShiftSemitones = getFloat(json, "pitchShiftSemitones", p.autoTune.pitchShiftSemitones);
    p.autoTune.formantShiftSemitones = getFloat(json, "formantShiftSemitones", p.autoTune.formantShiftSemitones);

    p.enhancer.noiseReductionEnabled = getBool(json, "noiseReductionEnabled", p.enhancer.noiseReductionEnabled);
    p.enhancer.noiseReductionAmount = getFloat(json, "noiseReductionAmount", p.enhancer.noiseReductionAmount);
    p.enhancer.deEsserEnabled = getBool(json, "deEsserEnabled", p.enhancer.deEsserEnabled);
    p.enhancer.deEsserAmount = getFloat(json, "deEsserAmount", p.enhancer.deEsserAmount);
    p.enhancer.compressorEnabled = getBool(json, "compressorEnabled", p.enhancer.compressorEnabled);
    p.enhancer.compThresholdDb = getFloat(json, "compThresholdDb", p.enhancer.compThresholdDb);
    p.enhancer.compRatio = getFloat(json, "compRatio", p.enhancer.compRatio);
    p.enhancer.compAttackMs = getFloat(json, "compAttackMs", p.enhancer.compAttackMs);
    p.enhancer.compReleaseMs = getFloat(json, "compReleaseMs", p.enhancer.compReleaseMs);
    p.enhancer.compMakeupDb = getFloat(json, "compMakeupDb", p.enhancer.compMakeupDb);
    p.enhancer.eqEnabled = getBool(json, "eqEnabled", p.enhancer.eqEnabled);
    p.enhancer.eqHighPassHz = getFloat(json, "eqHighPassHz", p.enhancer.eqHighPassHz);
    p.enhancer.eqLowGainDb = getFloat(json, "eqLowGainDb", p.enhancer.eqLowGainDb);
    p.enhancer.eqLowMidGainDb = getFloat(json, "eqLowMidGainDb", p.enhancer.eqLowMidGainDb);
    p.enhancer.eqHighMidGainDb = getFloat(json, "eqHighMidGainDb", p.enhancer.eqHighMidGainDb);
    p.enhancer.eqAirGainDb = getFloat(json, "eqAirGainDb", p.enhancer.eqAirGainDb);
    p.enhancer.vocalEnhancement = getFloat(json, "vocalEnhancement", p.enhancer.vocalEnhancement);
    p.enhancer.limiterEnabled = getBool(json, "limiterEnabled", p.enhancer.limiterEnabled);
    p.enhancer.limiterCeilingDb = getFloat(json, "limiterCeilingDb", p.enhancer.limiterCeilingDb);

    p.effects.echoMix = getFloat(json, "echoMix", p.effects.echoMix);
    p.effects.echoTimeMs = getFloat(json, "echoTimeMs", p.effects.echoTimeMs);
    p.effects.echoFeedback = getFloat(json, "echoFeedback", p.effects.echoFeedback);
    p.effects.delayMix = getFloat(json, "delayMix", p.effects.delayMix);
    p.effects.delayTimeLMs = getFloat(json, "delayTimeLMs", p.effects.delayTimeLMs);
    p.effects.delayTimeRMs = getFloat(json, "delayTimeRMs", p.effects.delayTimeRMs);
    p.effects.delayFeedback = getFloat(json, "delayFeedback", p.effects.delayFeedback);
    p.effects.reverbMode = static_cast<ReverbMode>(getInt(json, "reverbMode", 0));
    p.effects.reverbMix = getFloat(json, "reverbMix", p.effects.reverbMix);
    p.effects.reverbSize = getFloat(json, "reverbSize", p.effects.reverbSize);
    p.effects.reverbDamping = getFloat(json, "reverbDamping", p.effects.reverbDamping);
    p.effects.chorusMix = getFloat(json, "chorusMix", p.effects.chorusMix);
    p.effects.chorusRateHz = getFloat(json, "chorusRateHz", p.effects.chorusRateHz);
    p.effects.chorusDepth = getFloat(json, "chorusDepth", p.effects.chorusDepth);
    p.effects.flangerMix = getFloat(json, "flangerMix", p.effects.flangerMix);
    p.effects.flangerRateHz = getFloat(json, "flangerRateHz", p.effects.flangerRateHz);
    p.effects.doublerMix = getFloat(json, "doublerMix", p.effects.doublerMix);
    p.effects.bassBoostDb = getFloat(json, "bassBoostDb", p.effects.bassBoostDb);
    p.effects.trebleBoostDb = getFloat(json, "trebleBoostDb", p.effects.trebleBoostDb);
    p.effects.warmVoice = getFloat(json, "warmVoice", p.effects.warmVoice);
    p.effects.brightVoice = getFloat(json, "brightVoice", p.effects.brightVoice);
    p.effects.deepVoice = getFloat(json, "deepVoice", p.effects.deepVoice);

    p.mixer.micGainDb = getFloat(json, "micGainDb", p.mixer.micGainDb);
    p.mixer.musicGainDb = getFloat(json, "musicGainDb", p.mixer.musicGainDb);
    p.mixer.masterGainDb = getFloat(json, "masterGainDb", p.mixer.masterGainDb);
    p.mixer.obsLivestreamMode = getBool(json, "obsLivestreamMode", p.mixer.obsLivestreamMode);
    return true;
}

bool PresetManager::savePresetToFile(const std::string& filePath, const VocalPreset& preset) {
    std::ofstream out(filePath, std::ios::binary);
    if (!out.is_open()) return false;
    out << serializeToJson(preset);
    return out.good();
}

bool PresetManager::loadPresetFromFile(const std::string& filePath, VocalPreset& outPreset) {
    std::ifstream in(filePath, std::ios::binary);
    if (!in.is_open()) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    return deserializeFromJson(ss.str(), outPreset);
}

} // namespace pita::presets
