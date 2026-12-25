cmake_minimum_required(VERSION 3.22)

project(DVDMachine VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(DVD_BUILD_PLUGIN "Build the JUCE plugin (VST3/AU/Standalone)" ON)
option(DVD_BUILD_TOOLS "Build dvd-render and the DSP tests" ON)
set(DVD_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout; if empty, JUCE is downloaded")

# ---------------------------------------------------------------------------
# DSP core: plain C++17, no JUCE. Shared by the plugin, the render tool and the tests.
add_library(dvd_dsp STATIC
    dsp/src/Params.cpp
    dsp/src/Machine.cpp
    dsp/src/Families.cpp
    dsp/src/Hats.cpp
    dsp/src/Chain.cpp
    dsp/src/Engine.cpp
    dsp/src/Factory.cpp
    dsp/src/Fx.cpp
    dsp/src/Life.cpp
    dsp/src/Master.cpp
    dsp/src/Sequencer.cpp)
target_include_directories(dvd_dsp PUBLIC dsp/include)
set_target_properties(dvd_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(dvd_dsp PRIVATE /W4)
else()
    target_compile_options(dvd_dsp PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
if(DVD_BUILD_TOOLS)
    add_executable(dvd-render tools/render/main.cpp)
    target_link_libraries(dvd-render PRIVATE dvd_dsp)

    add_executable(dvd-tests tests/dsp_tests.cpp)
    target_link_libraries(dvd-tests PRIVATE dvd_dsp)

    enable_testing()
    add_test(NAME dsp COMMAND dvd-tests)
endif()

# ---------------------------------------------------------------------------
if(DVD_BUILD_PLUGIN)
    if(DVD_JUCE_DIR)
        add_subdirectory(${DVD_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 9.0.6
            GIT_SHALLOW ON)
        FetchContent_MakeAvailable(JUCE)
    endif()

    set(DVD_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND DVD_FORMATS AU)
    endif()

    juce_add_plugin(DVDMachine
        COMPANY_NAME "DVD"
        BUNDLE_ID "art.dvd.drum"
        PLUGIN_MANUFACTURER_CODE Dvdx
        PLUGIN_CODE Dm01
        FORMATS ${DVD_FORMATS}
        PRODUCT_NAME "dvd.drum"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        NEEDS_WEB_BROWSER TRUE
        NEEDS_WEBVIEW2 TRUE
        VST3_CATEGORIES Instrument Drum
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        COPY_PLUGIN_AFTER_BUILD FALSE)

    # The front panel: HTML/JS plus fonts, served to the web view from memory.
    juce_add_binary_data(dvd_ui_data SOURCES
        plugin/ui/index.html
        plugin/ui/fonts/vt323.woff2
        plugin/ui/fonts/inter-500.woff2
        plugin/ui/fonts/inter-700.woff2)
    set_target_properties(dvd_ui_data PROPERTIES POSITION_INDEPENDENT_CODE ON)

    target_sources(DVDMachine PRIVATE
        plugin/PluginProcessor.cpp
        plugin/PluginEditor.cpp
        plugin/DragBar.cpp
        plugin/OscBridge.cpp)

    target_compile_definitions(DVDMachine PUBLIC
        JUCE_WEB_BROWSER=1
        JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(DVDMachine
        PRIVATE
            dvd_dsp
            dvd_ui_data
            juce::juce_audio_utils
            juce::juce_gui_extra
            juce::juce_osc
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    # Host-side smoke test of the processor (MIDI -> audio, parameters, state).
    if(DVD_BUILD_TOOLS)
        juce_add_console_app(dvd-plugin-tests PRODUCT_NAME "dvd-plugin-tests" NEEDS_WEB_BROWSER TRUE NEEDS_WEBVIEW2 TRUE)
        target_sources(dvd-plugin-tests PRIVATE
            tests/plugin_tests.cpp
            plugin/PluginProcessor.cpp
            plugin/PluginEditor.cpp
            plugin/DragBar.cpp
            plugin/OscBridge.cpp)
        target_compile_definitions(dvd-plugin-tests PRIVATE
            JUCE_WEB_BROWSER=1
            JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
            JUCE_USE_CURL=0
            JucePlugin_Name="dvd.drum")
        target_link_libraries(dvd-plugin-tests PRIVATE
            dvd_dsp
            dvd_ui_data
            juce::juce_audio_utils
            juce::juce_osc
            juce::juce_recommended_config_flags)
        add_test(NAME plugin COMMAND dvd-plugin-tests)
    endif()
endif()
