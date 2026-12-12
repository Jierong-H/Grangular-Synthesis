/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "Oscillators.h"
#include "Delay.h"
#include <juce_dsp/juce_dsp.h>
#include "Grain.h"
#include <atomic>
#include <memory>

//==============================================================================
/**
*/

// add SourceAudioType enum class to store binary data
enum class SourceAudioType
{
    Singing,
    Speaking,
    Violin_Mozart,
    Piano_PourIrina,
    Guitar_String,
    Gong_Hit
};

class MyPluginAudioProcessor  : public juce::AudioProcessor, 
    public juce::AudioProcessorValueTreeState::Listener,
    public juce::Timer
{
public:
    //==============================================================================
    MyPluginAudioProcessor();
    ~MyPluginAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    void loadSourceBufferFromBinary(SourceAudioType type);
    std::atomic<bool> shouldReloadSourceBuffer{ false };

    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void MyPluginAudioProcessor::timerCallback()override;
    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

private:
    //==============================================================================
    using APVTS = juce::AudioProcessorValueTreeState;

    APVTS apvts;

    std::atomic<float>* currentAudioParam;  // current selected BinaryData

    std::atomic<float>* playModeParam = nullptr;

    std::atomic<float>* grainSizeParam = nullptr;
    std::atomic<float>* grainDensityParam = nullptr;
    std::atomic<float>* grainVolumeParam = nullptr;

    std::atomic<float>* envelopTypeParam = nullptr;

    std::atomic<float>* filterModeParam = nullptr;
    std::atomic<float>* filterTypeParam = nullptr;
    std::atomic<float>* baseCutoffParam = nullptr;
    std::atomic<float>* cutoffJitterRangeParam = nullptr;
    std::atomic<float>* baseResonanceParam = nullptr;
    std::atomic<float>* resonanceJitterRangeParam = nullptr;

    std::atomic<float>* delayModeParam = nullptr;
    std::atomic<float>* delayTimeParam = nullptr;
    std::atomic<float>* feedbackGainParam = nullptr;
    std::atomic<float>* dryWetParam = nullptr;

  

    /// setup UI parameters
    APVTS::ParameterLayout createParameterLayout()
    {
        APVTS::ParameterLayout layout;

        // id, name, min, max, default

        layout.add(std::make_unique<juce::AudioParameterChoice>("sourceAudio", "Source Audio",
            juce::StringArray{ "Singing","Speaking", "Violin_Mozart", "Piano_PourIrina", "Guitar_String", "Gong_Hit" }, 0));
    
        layout.add(std::make_unique<juce::AudioParameterChoice>("playMode", "Play Mode",
            juce::StringArray{ "Sequential", "Random" }, 0));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("grainSize", 1),  
            "Grain Size (mS)",                       
            1.0f,                               
            1000.0f,                             
            50.0f                              // millisecond
        ));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID( "grainDensity", 1 ),
            "Grain Density",
            juce::NormalisableRange<float>(1.0f, 300.0f, 1.0f), 50.0f));

        // grain volume
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            "grainVolumeDb",            
            "Grain Volume (dB)",        
            juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f),
            -10.0f      
        ));
        
        layout.add(std::make_unique<juce::AudioParameterChoice>(
             "envelopeType",                        
             "Envelope Type",                     
             juce::StringArray{ "Flat", "Hann", "Hamming", "Triangular", "Blackman", "Gaussian", "Exponential", "InverseExponential", "Sine", "Random"},
             0                                      // default：Flat
        ));
       

        //Filter parameters
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            "filterMode",
            "Filter Mode",
            juce::StringArray{ "Off", "On"},
            0
        ));

        layout.add(std::make_unique<juce::AudioParameterChoice>("filterType", "Filter Type",
            juce::StringArray{ "Low Pass", "High Pass", "Band Pass" }, 0
        ));

        layout.add(std::make_unique<juce::AudioParameterFloat>("baseCutoff", "Base Cutoff",
            juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f), 1000.0f
        ));

        layout.add(std::make_unique<juce::AudioParameterFloat>("cutoffJitterRange", "Cutoff Jitter Range",
            juce::NormalisableRange<float>(0.0f, 1000.0f, 1.0f), 100.0f));


        layout.add(std::make_unique<juce::AudioParameterFloat>("baseResonance", "Base Resonance",
            juce::NormalisableRange<float>(0.1f, 10.0f, 0.01f), 0.4f));

        layout.add(std::make_unique<juce::AudioParameterFloat>("resonanceJitterRange", "Resonance Jitter Range",
            juce::NormalisableRange<float>(0.0f, 2.0f, 0.1f), 0.1f));
       


        // Delay parameters
        layout.add(std::make_unique<juce::AudioParameterChoice>("delayMode", "Delay Mode",
            juce::StringArray{ "Off", "On" }, 0 ));

       layout.add(std::make_unique<juce::AudioParameterFloat>("delayTime", "Delay Time",
            juce::NormalisableRange<float>(0.0f, 2.0f, 0.1f), 0.5f));

        layout.add(std::make_unique<juce::AudioParameterFloat>("feedbackGain", "Feedback Gain",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.1f), 0.5f));

        layout.add(std::make_unique<juce::AudioParameterFloat>("dryWet", "Dry Wet",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.1f), 0.5f));

       
        return layout;
    }
    // things to control


    juce::AudioFormatManager formatManager;
    


      // source audio variables  
    std::shared_ptr<juce::AudioBuffer<float>> sourceBuffer;    // buffer used to store input audio
    std::mutex bufferMutex;            // Protect shared buffer
    int lastSourceAudioChoice = -1;           // Stores the index of the last loaded audio selection
    int currentAudioChoice;                   //the current selected audio index
    SourceAudioType currentAudio;           // the current loaded audio type as an enum value 
    int requestedAudioChoice = -1;            //most recent requested audio index, hasn't yet been loaded
      

    // output ring buffer variable
    juce::AudioBuffer<float> ringOutputBuffer;       // A ring Output buffer is used to avoid real-time audio glitches
    int ringBufferSize = 0;          // ring buffer size
    int ringBufferWritePos = 0;      // write position of ringBuffer
    int ringBufferReadPos = 0;      // read postion of ring buffer


    // grain variable
    std::vector<std::unique_ptr<Grain>> activeGrains;    // used to store all the active Grain instances
    double timeSinceLastGrain = 0.0;
    int sourceStart = 0;       // the start position in the source buffer to get samples 


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyPluginAudioProcessor)

};


