cmake_minimum_required(VERSION 3.22)
project(KladbishcheNormisov VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
  add_compile_options(/utf-8)
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(KN
  COMPANY_NAME "lovesosa4ever"
  PLUGIN_MANUFACTURER_CODE Ls4e
  PLUGIN_CODE Kn0v
  FORMATS VST3
  PRODUCT_NAME "Kladbishche Normis0v")
target_sources(KN PRIVATE Source/Plugin.cpp)
target_compile_definitions(KN PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(KN PRIVATE juce::juce_audio_processors juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
