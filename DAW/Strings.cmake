# Included after JUCE is loaded by the DAW project.
foreach(target CrownGuitar CrownBass)
  if(target STREQUAL "CrownGuitar")
    set(code KCsG)
    set(bass 0)
    set(ver 2.0.0)
  else()
    set(code KCsB)
    set(bass 1)
    set(ver 2.0.1)
  endif()
  juce_add_plugin(${target} VERSION ${ver} COMPANY_NAME "KingK Audio" BUNDLE_ID "com.kingkstudio.${target}"
    PLUGIN_MANUFACTURER_CODE KKVX PLUGIN_CODE ${code} PRODUCT_NAME "${target}"
    FORMATS VST3 IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE VST3_CATEGORIES Instrument Guitar)
  target_sources(${target} PRIVATE Source/StringPlugin.cpp)
  target_compile_definitions(${target} PRIVATE CROWN_EXTERNAL=1 CROWN_BASS=${bass}
    PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(${target} PRIVATE StudioAssets juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
endforeach()
