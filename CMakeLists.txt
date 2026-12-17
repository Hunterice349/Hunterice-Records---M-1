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
# Copy the user-supplied M-1 front-panel artwork to ASCII resource names.
# JUCE BinaryData identifiers are generated from these stable filenames.
set(M1_CHASSIS_ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/Chassis")
set(M1_GENERATED_ASSETS "${CMAKE_CURRENT_BINARY_DIR}/m1_chassis_assets")
file(MAKE_DIRECTORY "${M1_GENERATED_ASSETS}")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/Assets/Case.jpg" "${M1_GENERATED_ASSETS}/M1Chassis.jpg" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/D.png" "${M1_GENERATED_ASSETS}/ButtonD.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/MK.png" "${M1_GENERATED_ASSETS}/ButtonMK.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/DU.png" "${M1_GENERATED_ASSETS}/ButtonDU.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/Color.png" "${M1_GENERATED_ASSETS}/DialColor.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/Scretch.png" "${M1_GENERATED_ASSETS}/DialScratch.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/Mix A.png" "${M1_GENERATED_ASSETS}/DialMixA.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/Pan A.png" "${M1_GENERATED_ASSETS}/DialPanA.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/Mix B.png" "${M1_GENERATED_ASSETS}/DialMixB.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/Pan B.png" "${M1_GENERATED_ASSETS}/DialPanB.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/Track A.png" "${M1_GENERATED_ASSETS}/TrackA.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/Track B.png" "${M1_GENERATED_ASSETS}/TrackB.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/Экран BPM.png" "${M1_GENERATED_ASSETS}/BPMScreen.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/BPM меньше стрелка.png" "${M1_GENERATED_ASSETS}/ArrowDown.png" COPYONLY)
configure_file("${M1_CHASSIS_ASSETS}/BPM больше стрелка.png" "${M1_GENERATED_ASSETS}/ArrowUp.png" COPYONLY)
juce_add_binary_data(M1Assets NAMESPACE M1Assets SOURCES
  "${M1_GENERATED_ASSETS}/M1Chassis.jpg"
  "${M1_GENERATED_ASSETS}/ButtonD.png"
  "${M1_GENERATED_ASSETS}/ButtonMK.png"
  "${M1_GENERATED_ASSETS}/ButtonDU.png"
  "${M1_GENERATED_ASSETS}/DialColor.png"
  "${M1_GENERATED_ASSETS}/DialScratch.png"
  "${M1_GENERATED_ASSETS}/DialMixA.png"
  "${M1_GENERATED_ASSETS}/DialPanA.png"
  "${M1_GENERATED_ASSETS}/DialMixB.png"
  "${M1_GENERATED_ASSETS}/DialPanB.png"
  "${M1_GENERATED_ASSETS}/TrackA.png"
  "${M1_GENERATED_ASSETS}/TrackB.png"
  "${M1_GENERATED_ASSETS}/BPMScreen.png"
  "${M1_GENERATED_ASSETS}/ArrowDown.png"
  "${M1_GENERATED_ASSETS}/ArrowUp.png"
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
target_include_directories(M1DspTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty)
target_compile_definitions(M1DspTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(M1DspTests PRIVATE
  juce::juce_audio_basics juce::juce_dsp
  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
enable_testing()
add_test(NAME M1DspTests COMMAND M1DspTests)
