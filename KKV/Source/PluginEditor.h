#pragma once
#include "PluginProcessor.h"
#include "../../Shared/HostedTextFocus.h"
class KingKVoxAudioProcessorEditor final: public juce::AudioProcessorEditor {
public:
 explicit KingKVoxAudioProcessorEditor(Processor&);
 ~KingKVoxAudioProcessorEditor()override;
 void resized() override;
 struct Panel;
 std::unique_ptr<Panel> panel;
 KksHostedText::Tracker textFocus{*this};
};
