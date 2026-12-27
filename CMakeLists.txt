cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")   # one Mac build for Apple Silicon and Intel
project(SHPITZ VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no extra Windows runtime to install

set(JUCE_PATH "" CACHE PATH "Local JUCE folder. Empty downloads it.")
if(JUCE_PATH)
  add_subdirectory(${JUCE_PATH} JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(SHPITZ
  COMPANY_NAME "adam balagan" BUNDLE_ID com.adambalagan.shpitz
  PLUGIN_MANUFACTURER_CODE Adba PLUGIN_CODE Shpz
  FORMATS ${FORMATS} PRODUCT_NAME "SHPITZ" VERSION 1.0.0
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Fx Dynamics AU_MAIN_TYPE kAudioUnitType_Effect
  COPY_PLUGIN_AFTER_BUILD FALSE)

set(DEFS JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_sources(SHPITZ PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(SHPITZ PUBLIC ${DEFS})
target_link_libraries(SHPITZ PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

option(SHPITZ_TESTS "Build the test program" OFF)
if(SHPITZ_TESTS)
  juce_add_console_app(shpitztest PRODUCT_NAME shpitztest)
  target_sources(shpitztest PRIVATE Tests/test.cpp Source/Processor.cpp Source/Editor.cpp)
  target_compile_definitions(shpitztest PRIVATE ${DEFS} JUCE_PLUGINHOST_VST3=1)
  target_link_libraries(shpitztest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
