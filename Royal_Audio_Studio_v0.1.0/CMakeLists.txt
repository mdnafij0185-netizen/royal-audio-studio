cmake_minimum_required(VERSION 3.22)
project(RoyalAudioStudio VERSION 0.1.0 LANGUAGES C CXX)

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
    JUCE_MODAL_LOOPS_PERMITTED=0)

juce_add_gui_app(RoyalAudioStudio
    PRODUCT_NAME "Royal Audio Studio"
    COMPANY_NAME "Royal Audio Studio"
    VERSION ${PROJECT_VERSION})

target_sources(RoyalAudioStudio PRIVATE
    app/Main.cpp
    app/MainComponent.cpp
    app/SettingsPanel.cpp
    app/AppSettings.cpp
    app/Commands.cpp
    app/Strings.cpp)

target_compile_definitions(RoyalAudioStudio PRIVATE
    ${RAS_DEFINES}
    RAS_VERSION="${PROJECT_VERSION}")

target_link_libraries(RoyalAudioStudio
    PRIVATE juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

enable_testing()
juce_add_console_app(RasTests PRODUCT_NAME "RasTests")
target_sources(RasTests PRIVATE
    tests/CoreTests.cpp
    app/MainComponent.cpp
    app/SettingsPanel.cpp
    app/AppSettings.cpp
    app/Commands.cpp
    app/Strings.cpp)
target_include_directories(RasTests PRIVATE app)
target_compile_definitions(RasTests PRIVATE ${RAS_DEFINES} RAS_VERSION="${PROJECT_VERSION}")
target_link_libraries(RasTests
    PRIVATE juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags)
add_test(NAME core COMMAND RasTests)
