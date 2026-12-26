cmake_minimum_required(VERSION 3.22)
project(PitaAiVoiceStudio VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PITA_ENABLE_ASIO "Enable Steinberg ASIO SDK if provided via PITA_ASIO_SDK_DIR" OFF)
set(PITA_ASIO_SDK_DIR "" CACHE PATH "Path to Steinberg ASIO SDK")

include(FetchContent)

# Fetch official JUCE 8.0.4 (supports Windows 10/11 WASAPI, ASIO, VST3 Hosting)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# Standalone DSP + Session Library (also testable headlessly without GUI)
add_library(PitaDspCore STATIC
    Source/DSP/YinPitchDetector.cpp
    Source/DSP/PitchFormantShifter.cpp
    Source/DSP/VocalEnhancer.cpp
    Source/DSP/VocalEffects.cpp
    Source/DSP/PitaDspEngine.cpp
    Source/Presets/VoiceProfiles.cpp
    Source/Presets/PresetManager.cpp
    Source/Audio/MultiTrackModel.cpp
    Source/Project/ProjectSerializer.cpp
)
target_include_directories(PitaDspCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Source)

# Desktop Application Target
juce_add_gui_app(PitaAiVoiceStudio
    PRODUCT_NAME "PITA AI VOICE STUDIO"
    COMPANY_NAME "PITA Audio"
    VERSION "1.0.0"
    BUNDLE_ID "com.pitaaudio.voicestudio"
)

target_sources(PitaAiVoiceStudio PRIVATE
    Source/Main.cpp
    Source/Audio/PitaAudioEngine.cpp
    Source/Audio/VstHostManager.cpp
    Source/Audio/AudioExporter.cpp
    Source/UI/PitaLookAndFeel.cpp
    Source/UI/Waveform3DComponent.cpp
    Source/UI/MultiTrackTimelineComponent.cpp
    Source/UI/MainComponent.cpp
)

target_compile_definitions(PitaAiVoiceStudio PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:PitaAiVoiceStudio,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:PitaAiVoiceStudio,JUCE_VERSION>"
    JUCE_PLUGINHOST_VST3=1
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=1
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_USE_LAME_AUDIO_FORMAT=1
    $<$<BOOL:${PITA_ENABLE_ASIO}>:JUCE_ASIO=1>
)

if(PITA_ENABLE_ASIO AND PITA_ASIO_SDK_DIR)
    target_include_directories(PitaAiVoiceStudio PRIVATE "${PITA_ASIO_SDK_DIR}/common")
endif()

target_link_libraries(PitaAiVoiceStudio PRIVATE
    PitaDspCore
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_core
    juce::juce_data_structures
    juce::juce_dsp
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

if(WIN32)
    target_link_libraries(PitaAiVoiceStudio PRIVATE mfplat mfreadwrite mfuuid)
endif()

# Unit Test Executable
enable_testing()
add_executable(PitaDspTests Tests/test_dsp_engine.cpp)
target_link_libraries(PitaDspTests PRIVATE PitaDspCore)
add_test(NAME PitaDspTests COMMAND PitaDspTests)
