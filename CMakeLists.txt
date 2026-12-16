cmake_minimum_required(VERSION 3.22)
project(HuntericeRecordsM1 VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(M1_BUILD_AU "Build AU on macOS" ON)
include(FetchContent)
set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(M1_FORMATS VST3)
if(APPLE AND M1_BUILD_AU)
  list(APPEND M1_FORMATS AU)
endif()
juce_add_binary_data(M1Assets NAMESPACE M1Assets SOURCES
  Assets/Case.jpg Assets/KnobColor.png Assets/KnobScratch.png
  Assets/KnobMixA.png Assets/KnobPanA.png Assets/KnobMixB.png Assets/KnobPanB.png Assets/ButtonDU.png
  Assets/ButtonD.png Assets/ButtonMK.png Assets/ArrowLeft.png Assets/ArrowRight.png
  Assets/BpmScreen.png Assets/WaveA.png Assets/WaveB.png
  Assets/Rendered3D/M1_knobs_atlas.png Assets/Rendered3D/M1_buttons_atlas.png
  tools/du/m1_du.py)
juce_add_plugin(HuntericeRecordsM1
  COMPANY_NAME "Hunterice Records"
  BUNDLE_ID "com.hunterice.records.m1"
  PLUGIN_MANUFACTURER_CODE Hntr
  PLUGIN_CODE M1xx
  PRODUCT_NAME "Hunterice Records M-1"
  DESCRIPTION "Dual-deck mashup and DJ instrument"
  FORMATS ${M1_FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Instrument Synth)
juce_generate_juce_header(HuntericeRecordsM1)
target_sources(HuntericeRecordsM1 PRIVATE Source/PluginProcessor.cpp Source/PluginProcessor.h Source/PluginEditor.cpp Source/PluginEditor.h Source/MatchKey.cpp Source/MatchKey.h Source/BpmEngine.cpp Source/BpmEngine.h)
target_compile_definitions(HuntericeRecordsM1 PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(HuntericeRecordsM1 PRIVATE M1Assets juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_gui_extra
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(MSVC)
  target_compile_options(HuntericeRecordsM1 PRIVATE /W4 /permissive- /EHsc)
else()
  target_compile_options(HuntericeRecordsM1 PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Deterministic offline tests for the analysis and pitch-processing DSP.
juce_add_console_app(M1DspTests PRODUCT_NAME "M-1 DSP Tests")
juce_generate_juce_header(M1DspTests)
target_sources(M1DspTests PRIVATE
  tests/DspAnalysisTests.cpp
  Source/BpmEngine.cpp Source/BpmEngine.h
  Source/MatchKey.cpp Source/MatchKey.h)
target_include_directories(M1DspTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(M1DspTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(M1DspTests PRIVATE
  juce::juce_audio_basics juce::juce_dsp
  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
enable_testing()
add_test(NAME M1DspTests COMMAND M1DspTests)
