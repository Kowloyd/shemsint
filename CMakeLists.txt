cmake_minimum_required(VERSION 3.22)
project(SHEMSINT VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
# Universal Binary (Apple Silicon M1-M5 native arm64 + Intel) unless the caller overrides it
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()

# ---- JUCE: use a local checkout if JUCE_DIR is given, otherwise download it ----
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(SHEMSINT
    COMPANY_NAME                "SHEMSINT"
    VERSION                     1.1.0
    PRODUCT_NAME                "SHEMSINT"
    BUNDLE_ID                   "com.shemsint.synth"
    PLUGIN_MANUFACTURER_CODE    Shem
    PLUGIN_CODE                 Shs1
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     TRUE
    VST3_CATEGORIES             Instrument Synth
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice)

juce_add_binary_data(SHEMSINT_Assets SOURCES
    Resources/Montserrat-ExtraBold.ttf
    Resources/Montserrat-SemiBold.ttf
    Resources/Montserrat-Regular.ttf
    Resources/paint_sage.png
    Resources/wear_overlay.png
    Resources/brushed_metal.png
    Resources/plate_black.png
    Resources/wood.png
    Resources/logo.png)
set_target_properties(SHEMSINT_Assets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(SHEMSINT PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Presets.cpp)

target_include_directories(SHEMSINT PRIVATE Source)

target_compile_definitions(SHEMSINT PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# Sandbox / CI containers without X11-extension and ALSA headers
option(SHEMSINT_MINIMAL_LINUX_DEPS "Build without ALSA/Xrandr/Xinerama/Xcursor (headless CI)" OFF)
if(SHEMSINT_MINIMAL_LINUX_DEPS)
    target_compile_definitions(SHEMSINT PUBLIC JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0
        JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
endif()

target_link_libraries(SHEMSINT
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        SHEMSINT_Assets
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- engine tests (no JUCE): ctest -C Release ----
option(SHEMSINT_BUILD_TESTS "Build the DSP / MIDI test executables" ON)
if(SHEMSINT_BUILD_TESTS)
    enable_testing()
    foreach(t render_test midi_sync_test midilearn_test calibrate_levels)
        add_executable(shemsint_${t} tools/${t}.cpp Source/Presets.cpp)
        target_include_directories(shemsint_${t} PRIVATE Source)
    endforeach()
    add_executable(shemsint_stress_test tools/stress_test.cpp Source/Presets.cpp)
    target_include_directories(shemsint_stress_test PRIVATE Source)
    target_compile_definitions(shemsint_stress_test PRIVATE SHEM_PROBES=1)
    add_test(NAME midi_sync COMMAND shemsint_midi_sync_test)
    add_test(NAME midi_learn COMMAND shemsint_midilearn_test)
    add_test(NAME presets_render COMMAND shemsint_render_test "")
endif()
