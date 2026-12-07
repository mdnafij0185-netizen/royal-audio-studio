cmake_minimum_required(VERSION 3.22)
project(RoyalAudioStudio VERSION 0.9.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
    add_compile_options(/utf-8)
endif()

# JUCE: set RAS_JUCE_DIR to use a local copy, otherwise it is downloaded.
set(RAS_JUCE_DIR "" CACHE PATH "Local JUCE source folder (optional)")
if(RAS_JUCE_DIR)
    add_subdirectory("${RAS_JUCE_DIR}" "${CMAKE_BINARY_DIR}/juce" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.17-security
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(RAS_DEFINES
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_USE_MP3AUDIOFORMAT=1)

juce_add_gui_app(RoyalAudioStudio
    PRODUCT_NAME "Royal Audio Studio"
    COMPANY_NAME "Royal Audio Studio"
    VERSION ${PROJECT_VERSION})

target_sources(RoyalAudioStudio PRIVATE
    app/Main.cpp
    audio_engine/Document.cpp
    audio_engine/Processing.cpp
    audio_engine/AudioFiles.cpp
    audio_engine/Engine.cpp
    audio_engine/Mixer.cpp
    audio_engine/TimeFormat.cpp audio_engine/VoiceMatch.cpp audio_engine/Mastering.cpp
    app/SelectionBar.cpp
    app/MusicPanel.cpp
    app/Waveform.cpp
    app/Inspector.cpp
    app/Widgets.cpp
    app/MainComponent.cpp
    app/SettingsPanel.cpp
    app/AppSettings.cpp
    app/Commands.cpp
    app/Strings.cpp)

target_include_directories(RoyalAudioStudio PRIVATE app audio_engine)
target_compile_definitions(RoyalAudioStudio PRIVATE
    ${RAS_DEFINES}
    RAS_VERSION="${PROJECT_VERSION}")

target_link_libraries(RoyalAudioStudio
    PRIVATE juce::juce_gui_extra juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Shine: small free MP3 encoder (LGPL 2), see third_party/shine/README.md
add_library(ras_shine STATIC
    third_party/shine/ras_mp3.c
    third_party/shine/src/bitstream.c third_party/shine/src/huffman.c third_party/shine/src/l3bitstream.c
    third_party/shine/src/l3loop.c third_party/shine/src/l3mdct.c third_party/shine/src/l3subband.c
    third_party/shine/src/layer3.c third_party/shine/src/reservoir.c third_party/shine/src/tables.c)
target_include_directories(ras_shine PUBLIC third_party/shine)
target_include_directories(ras_shine PRIVATE third_party/shine/src)
if(UNIX)
    target_link_libraries(ras_shine PRIVATE m)
endif()
if(MSVC)
    target_compile_definitions(ras_shine PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_link_libraries(RoyalAudioStudio PRIVATE ras_shine)

enable_testing()
juce_add_console_app(RasTests PRODUCT_NAME "RasTests")
target_sources(RasTests PRIVATE
    tests/CoreTests.cpp
    audio_engine/Document.cpp
    audio_engine/Processing.cpp
    audio_engine/AudioFiles.cpp
    audio_engine/Engine.cpp
    audio_engine/Mixer.cpp
    audio_engine/TimeFormat.cpp audio_engine/VoiceMatch.cpp audio_engine/Mastering.cpp
    app/SelectionBar.cpp
    app/MusicPanel.cpp
    app/Waveform.cpp
    app/Inspector.cpp
    app/Widgets.cpp
    app/MainComponent.cpp
    app/SettingsPanel.cpp
    app/AppSettings.cpp
    app/Commands.cpp
    app/Strings.cpp)
target_include_directories(RasTests PRIVATE app audio_engine)
target_compile_definitions(RasTests PRIVATE ${RAS_DEFINES} RAS_VERSION="${PROJECT_VERSION}")
target_link_libraries(RasTests
    PRIVATE juce::juce_gui_extra juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)
target_link_libraries(RasTests PRIVATE ras_shine)
add_test(NAME core COMMAND RasTests)
