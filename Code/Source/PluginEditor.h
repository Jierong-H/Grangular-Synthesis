/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
/**
*/
class MyPluginAudioProcessorEditor  : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    MyPluginAudioProcessorEditor (MyPluginAudioProcessor&);
    ~MyPluginAudioProcessorEditor() override;

    //==============================================================================
    void timerCallback() override;

    void paint (juce::Graphics&) override;
    void resized() override;




private:
    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    MyPluginAudioProcessor& audioProcessor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyPluginAudioProcessorEditor)
};
