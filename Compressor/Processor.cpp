#include <juce_audio_utils/juce_audio_utils.h>
#include "../DAW/Source/Suite.h"
namespace kks {
using namespace juce;
using Buffer=AudioBuffer<float>;
#include "../DAW/Source/MixReading.h"
#include "../DAW/Source/Comp.h"
#include "../DAW/Source/CompView.h"
#include "Effect.h"
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new kks::Effect();}
