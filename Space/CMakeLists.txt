cmake_minimum_required(VERSION 3.24)
set(version 2.0.44)
project(CrownSpace VERSION ${version} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
  add_compile_options(/bigobj /utf-8)
endif()
add_subdirectory(../deps/juce juce)
juce_add_binary_data(CompArt SOURCES ../DAW/assets/RussoOne.ttf ../DAW/assets/ChakraPetch.ttf ../branding/Crown.png
  ../DAW/assets/CrownArt02Face.png ../DAW/assets/CrownArt02Rim.png ../DAW/assets/CrownArt02Cap.png
  ../DAW/assets/CrownArt10Face.png ../DAW/assets/CrownArt10Rim.png ../DAW/assets/CrownArt10Cap.png
  ../DAW/assets/CrownArt02Source.png ../DAW/assets/CrownArt10Source.png
  ../DAW/assets/CrownRoomStudio.png ../DAW/assets/CrownRoomHall.png
  ../DAW/assets/CrownRoomPlate.png ../DAW/assets/CrownRoomChamber.png ../DAW/assets/CrownRoomAmbience.png
  ../DAW/assets/CrownArtClean02.png ../DAW/assets/CrownArtClean10.png ../DAW/assets/CrownReverbFace.png ../DAW/assets/CrownDelayFace.png
  ../DAW/assets/CrownArtLayouts.json)

function(space kind code category)
  set(target Crown${kind})
  juce_add_plugin(${target} COMPANY_NAME KingKStudio PLUGIN_MANUFACTURER_CODE KkSt PLUGIN_CODE ${code}
    PRODUCT_NAME "Crown ${kind}" BUNDLE_ID studio.kingk.${kind} FORMATS VST3 VST3_CATEGORIES Fx ${category} COPY_PLUGIN_AFTER_BUILD FALSE)
  target_sources(${target} PRIVATE Processor.cpp)
  target_link_libraries(${target} PRIVATE CompArt juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
  target_compile_definitions(${target} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${target}_artefacts/$<CONFIG>/VST3/Crown ${kind}.vst3" DESTINATION VST3)
endfunction()
space(Reverb Cr06 Reverb)
space(Delay Cd06 Delay)
