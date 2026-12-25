cmake_minimum_required(VERSION 3.22)
project(KingKGuitar VERSION 0.2.1 LANGUAGES C CXX)
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8)
endif()
include(FetchContent)
FetchContent_Declare(JUCE URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.6.zip)
FetchContent_MakeAvailable(JUCE)
if(WIN32 AND (NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/art/KingK.png" OR NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/art/KingK.ico"))
 execute_process(COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/icon.ps1" COMMAND_ERROR_IS_FATAL ANY)
endif()
juce_add_plugin(KingKGuitar
 ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/art/KingK.png"
 COMPANY_NAME "KingK Audio"
 BUNDLE_ID "com.kingkstudio.kingkguitar"
 PLUGIN_MANUFACTURER_CODE KKVX
 PLUGIN_CODE KKG1
 FORMATS VST3 Standalone
 PRODUCT_NAME "KingKGuitar"
 IS_SYNTH FALSE
 NEEDS_MIDI_INPUT TRUE
 NEEDS_MIDI_OUTPUT FALSE
 COPY_PLUGIN_AFTER_BUILD FALSE
)
juce_generate_juce_header(KingKGuitar)
file(GLOB KKG_FONTS "${CMAKE_CURRENT_SOURCE_DIR}/fonts/*.ttf")
juce_add_binary_data(KKGArt SOURCES Hardware.png ../branding/Crown.png ${KKG_FONTS})
target_link_libraries(KingKGuitar PRIVATE KKGArt)
target_sources(KingKGuitar PRIVATE Source/PluginProcessor.cpp)
target_compile_features(KingKGuitar PRIVATE cxx_std_17)
target_compile_definitions(KingKGuitar PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(KingKGuitar PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)

# Pinned upstream NAM inference engine; build only library sources.
FetchContent_Declare(namcore GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git GIT_TAG a17870c3b0dfc0a3a49dc053d6f34d6bd2e7a018 GIT_SUBMODULES_RECURSE TRUE)
FetchContent_GetProperties(namcore)
if(NOT namcore_POPULATED)
  FetchContent_Populate(namcore)
endif()
file(GLOB_RECURSE NAM_SOURCES CONFIGURE_DEPENDS "${namcore_SOURCE_DIR}/NAM/*.cpp" "${namcore_SOURCE_DIR}/NAM/*.c")
add_library(kkg_nam STATIC ${NAM_SOURCES})
target_include_directories(kkg_nam PUBLIC "${namcore_SOURCE_DIR}" "${namcore_SOURCE_DIR}/Dependencies/eigen" "${namcore_SOURCE_DIR}/Dependencies/nlohmann")
target_compile_features(kkg_nam PUBLIC cxx_std_20)
target_compile_definitions(kkg_nam PUBLIC NAM_SAMPLE_FLOAT NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(KingKGuitar PRIVATE kkg_nam)
# NAM architectures register in static initializers. Retain all registration units.
if(MSVC)
 target_link_options(KingKGuitar INTERFACE "/WHOLEARCHIVE:$<TARGET_FILE:kkg_nam>")
endif()

# Bass insert shares the editor, cabinet library, audio chain and NAM kernels.
juce_add_plugin(KingKBass VERSION 1.0.2 COMPANY_NAME "KingK Audio"
 BUNDLE_ID "com.kingkstudio.kingkbass" PLUGIN_MANUFACTURER_CODE KKVX PLUGIN_CODE KKB1
 FORMATS VST3 PRODUCT_NAME "KingKBass" IS_SYNTH FALSE
 NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE COPY_PLUGIN_AFTER_BUILD FALSE)
juce_generate_juce_header(KingKBass)
target_sources(KingKBass PRIVATE Source/PluginProcessor.cpp)
target_compile_definitions(KingKBass PRIVATE KINGK_BASS=1 PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(KingKBass PRIVATE KKGArt kkg_nam juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
if(MSVC)
 target_link_options(KingKBass INTERFACE "/WHOLEARCHIVE:$<TARGET_FILE:kkg_nam>")
endif()

# Optional native standalone ASIO: supply licensed SDK locally.
set(KKG_ASIO_SDK "" CACHE PATH "Licensed Steinberg ASIO SDK root")
if(WIN32 AND EXISTS "${KKG_ASIO_SDK}/common/iasiodrv.h")

  target_compile_definitions(KingKGuitar PUBLIC JUCE_ASIO=1)
endif()

option(KKG_CHECKS "Build offline acceptance harness" OFF)
if(KKG_CHECKS)
 target_compile_definitions(KingKGuitar PRIVATE KKG_CHECKS=1)
 target_compile_definitions(KingKBass PRIVATE KKB_CHECKS=1)
 add_executable(KKBChecks tools/check.cpp)
 target_link_libraries(KKBChecks PRIVATE KingKBass)
 add_executable(KKGChecks tools/check.cpp)
 target_link_libraries(KKGChecks PRIVATE KingKGuitar)
 enable_testing()
 add_test(NAME signal COMMAND KKGChecks "${namcore_SOURCE_DIR}/example_models/lstm.nam")
endif()

add_executable(KKGTunerTest tools/tuner_test.cpp)
target_compile_features(KKGTunerTest PRIVATE cxx_std_17)
enable_testing()
add_test(NAME tuner COMMAND KKGTunerTest)
# Standalone-specific channel chooser. Never edit the shared JUCE installation.
if(WIN32)
 set(KKS_ASIO_SDK "" CACHE PATH "Steinberg ASIO SDK 2.3.5 root")
 if(NOT EXISTS "${KKS_ASIO_SDK}/common/iasiodrv.h")
  message(FATAL_ERROR "Supply -DKKS_ASIO_SDK=path/to/ASIOSDK")
 endif()
 # JUCE 8.0.6 expects long* in IASIO. Windows long is signed 32-bit even on x64.
 set(asio_local "${CMAKE_CURRENT_BINARY_DIR}/asio-compat")
 file(MAKE_DIRECTORY "${asio_local}")
 foreach(h asio.h iasiodrv.h asiosys.h)
  file(READ "${KKS_ASIO_SDK}/common/${h}" header)
  string(REPLACE "typedef int32_t ASIOInt32;" "typedef long ASIOInt32; static_assert(sizeof(long)==4);" header "${header}")
  file(WRITE "${asio_local}/${h}" "${header}")
 endforeach()
 target_include_directories(${PROJECT_NAME} PUBLIC "${asio_local}")
 target_compile_definitions(${PROJECT_NAME} PUBLIC JUCE_ASIO=1 JUCE_WASAPI=1 JUCE_DIRECTSOUND=1)
 set(client "${juce_SOURCE_DIR}/modules/juce_audio_plugin_client/juce_audio_plugin_client_Standalone.cpp")
 file(READ "${client}" source_text)
 file(READ "${juce_SOURCE_DIR}/modules/juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h" ui)
 string(REPLACE "true, false),\n              shouldMuteLabel" "false, false),\n              shouldMuteLabel" ui "${ui}")
 string(REPLACE "class SettingsComponent : public Component" "class SettingsComponent : public Component, private Timer" ui "${ui}")
 string(REPLACE "addAndMakeVisible (deviceSelector);" "addAndMakeVisible (statusLine); startTimerHz(3); addAndMakeVisible (deviceSelector);" ui "${ui}")
 string(REPLACE "deviceSelector.setBounds (r);" "statusLine.setBounds (r.removeFromBottom(26)); deviceSelector.setBounds (r);" ui "${ui}")
 string(REPLACE "deviceSelector.getHeight() + extraHeight" "deviceSelector.getHeight() + extraHeight + 26" ui "${ui}")
 string(REPLACE "AudioDeviceSelectorComponent deviceSelector;" [=[
 Label statusLine;
 void timerCallback() override {
  auto* d=owner.deviceManager.getCurrentAudioDevice();
  String status="No audio device open";
  if(d && d->isOpen()) status=String(d->isPlaying()?"Running   ":"Open   ")+d->getName()+"   /   "+String(int(d->getCurrentSampleRate()))+" Hz   /   "+String(d->getCurrentBufferSizeSamples())+" samples";
  statusLine.setText(status,dontSendNotification);
 }
 AudioDeviceSelectorComponent deviceSelector;]=] ui "${ui}")
 file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/SuiteWindow.h" "${ui}")
 string(REPLACE "<juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>" "\"SuiteWindow.h\"" source_text "${source_text}")
 string(REPLACE "options.filenameSuffix" "if (SystemStats::getEnvironmentVariable (\"KKS_PREVIEW\", \"\") == \"1\") options.applicationName += \"-Preview\";
        options.filenameSuffix" source_text "${source_text}")
 file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/SuiteStandalone.cpp" "${source_text}")
 set_source_files_properties("${client}" PROPERTIES HEADER_FILE_ONLY TRUE)
 target_sources(${PROJECT_NAME}_Standalone PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/SuiteStandalone.cpp")
endif()
