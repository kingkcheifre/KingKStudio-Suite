#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#include "../DAW/Source/SpaceFX.h"
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){
    return new kks::SpaceFX(juce::String(JucePlugin_Name)=="Crown Delay");
}
