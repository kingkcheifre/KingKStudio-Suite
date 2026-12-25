cmake_minimum_required(VERSION 3.22)
project(KingKDrums VERSION 1.0.10 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
if(MSVC)
 set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
 add_compile_options(/utf-8 /bigobj)
endif()
include(FetchContent)
FetchContent_Declare(JUCE URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.6.zip)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(KingKDrums COMPANY_NAME "KingK Audio" BUNDLE_ID "com.kingkstudio.kingkdrums"
 PLUGIN_MANUFACTURER_CODE KKVX PLUGIN_CODE KKD1 PRODUCT_NAME "KingKDrums"
 FORMATS Standalone VST3 ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/KKD.png"
 IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE VST3_CATEGORIES Instrument Drum)
juce_add_binary_data(Art SOURCES ../branding/Crown.png assets/kit.png assets/RussoOne.ttf assets/ChakraPetch.ttf)
if(WIN32)
  get_target_property(code_dir KingKDrums JUCE_GENERATED_SOURCES_DIRECTORY)
  add_custom_command(OUTPUT "${code_dir}/KingKDrums_resources.rc" APPEND DEPENDS "${CMAKE_CURRENT_LIST_FILE}")
endif()
target_sources(KingKDrums PRIVATE src/Plugin.cpp)
target_compile_definitions(KingKDrums PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_FLAC=1 JUCE_USE_OGGVORBIS=1)
target_link_libraries(KingKDrums PRIVATE Art juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
option(KKD_CHECKS "Run private offline tests" OFF)
if(KKD_CHECKS)
target_compile_definitions(KingKDrums PRIVATE KKD_TESTS=1)
add_executable(KKDTests src/Test.cpp)
target_link_libraries(KKDTests PRIVATE KingKDrums)
enable_testing()
add_test(NAME drums COMMAND KKDTests WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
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


# Offline installer utility. Restores verified FLAC stems to the existing mapped format.
if(WIN32)
 add_executable(KKDAssetTool src/AssetTool.cpp)
 target_include_directories(KKDAssetTool PRIVATE "${juce_SOURCE_DIR}/modules")
 target_compile_definitions(KKDAssetTool PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_USE_FLAC=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
 target_link_libraries(KKDAssetTool PRIVATE KingKDrums bcrypt)
endif()