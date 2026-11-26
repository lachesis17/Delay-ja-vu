cmake_minimum_required(VERSION 3.21)
project(Delay-ja-vu VERSION 1.2.0)

# set(CMAKE_C_COMPILER "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC/14.39.33519/bin/Hostx64/x64/cl.exe")
# set(CMAKE_CXX_COMPILER "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC/14.39.33519/bin/Hostx64/x64/cl.exe")

if(WIN32)
    find_program(C_COMPILER NAMES cl)
    find_program(CXX_COMPILER NAMES cl)

    if(C_COMPILER AND CXX_COMPILER)
        set(CMAKE_C_COMPILER ${C_COMPILER})
        set(CMAKE_CXX_COMPILER ${CXX_COMPILER})
    else()
        message(FATAL_ERROR "MSVC not found")
    endif()
endif()

#add_subdirectory(Ext/JUCE)

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

include(FetchContent)
set(FETCH_CONTENT_QUIET OFF)
FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG origin/master
        GIT_SHALLOW ON
        [[FIND_PACKAGE_ARGS 8.0.1 GLOBAL]] <-- Uncomment this funny little character if you don't wanna redownload juce every project but you gotta do some shennanigans which the juce cmake api docs talk you thru
)
FetchContent_MakeAvailable(JUCE)

set(FORMATS "VST3" "Standalone")

# Enable logging for debug builds
if(CMAKE_BUILD_TYPE MATCHES Debug)
    add_definitions(-DENABLE_LOGGING)
endif()

juce_add_plugin(Delay-ja-vu
        VERSION 1.2.0
        COMPANY_NAME lachesis17
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        #PLUGIN_MANUFACTURER_CODE 0000
        #PLUGIN_CODE Delay 0000
        FORMATS ${FORMATS}
        VST3_CATEGORIES "Fx"
        #BUNDLE_ID ""
        PLUGIN_NAME "Delay-ja-vu"
        PRODUCT_NAME "Delay-ja-vu"
        ICON_BIG "Resources/icon.png"
        ICON_SMALL "Resources/icon.png"
        )

target_compile_features(Delay-ja-vu PRIVATE cxx_std_17)

juce_generate_juce_header(Delay-ja-vu)

juce_add_binary_data(BinaryData SOURCES
        Resources/Orbitron.ttf
        Resources/Monomaniac.ttf
)

target_sources(Delay-ja-vu
    PRIVATE
        Source/PluginEditor.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginProcessor.h
        Source/DelayLine.h
        Source/ReverbLines.h
        Source/Filters.h
        Source/Tape.h
        Source/SignalLevels.h
        Source/LevelVisualiser.cpp
        Source/LevelVisualiser.h
        )

if(WIN32)
    target_sources(Delay-ja-vu PRIVATE Resources/resources.rc)
endif()

#add_subdirectory(Sources)

target_compile_definitions(Delay-ja-vu PUBLIC
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0) # very naughty

target_link_libraries(Delay-ja-vu
        PRIVATE
            # AudioPluginData           # If we'd created a binary data target, we'd link to it here
            BinaryData
            juce::juce_audio_utils
            juce::juce_core
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

# JUCE signs VST3 bundle before it writes Contents/Resources/moduleinfo.json,
# giving invalid signature, so sign again after build
if(APPLE)
    add_custom_command(TARGET Delay-ja-vu_VST3 POST_BUILD
        COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:Delay-ja-vu_VST3>"
        VERBATIM)
endif()
