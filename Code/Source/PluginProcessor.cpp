/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdint>


//==============================================================================
MyPluginAudioProcessor::MyPluginAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
#endif
apvts(*this, nullptr, "ParamTree", createParameterLayout())
{
    //get value from AudioProcessorValueTreeState
    playModeParam = apvts.getRawParameterValue("playMode");
    grainSizeParam = apvts.getRawParameterValue("grainSize");
    grainDensityParam = apvts.getRawParameterValue("grainDensity");
    grainVolumeParam = apvts.getRawParameterValue("grainVolumeDb"); // -60 db ~ 0

    envelopTypeParam = apvts.getRawParameterValue("envelopeType");

    filterModeParam = apvts.getRawParameterValue("filterMode");
    filterTypeParam = apvts.getRawParameterValue("filterType");
    baseCutoffParam = apvts.getRawParameterValue("baseCutoff");
    cutoffJitterRangeParam = apvts.getRawParameterValue("cutoffJitterRange");
    baseResonanceParam = apvts.getRawParameterValue("baseResonance");
    resonanceJitterRangeParam = apvts.getRawParameterValue("resonanceJitterRange");

    delayModeParam = apvts.getRawParameterValue("delayMode");
    delayTimeParam = apvts.getRawParameterValue("delayTime");
    feedbackGainParam = apvts.getRawParameterValue("feedbackGain");
    dryWetParam = apvts.getRawParameterValue("dryWet");
    currentAudioParam = apvts.getRawParameterValue("sourceAudio");

    apvts.addParameterListener("sourceAudio", this);
    startTimerHz(10); // launch timerCallback, 10 time every second



}

MyPluginAudioProcessor::~MyPluginAudioProcessor()
{
    stopTimer();
}


//==============================================================================
// ** PREPARE TO PLAY **
void MyPluginAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    // Use this method as the place to do any pre-playback
    // initialisation that you need..


    // set up output ring Buffer
    const int numChannels = getTotalNumOutputChannels();
    ringBufferSize = static_cast<int>(getSampleRate() * 20.0);
    ringOutputBuffer.setSize(numChannels, ringBufferSize);
    ringOutputBuffer.clear();
    ringBufferWritePos = 0;
    ringBufferReadPos = 0;

    //prepare to load audio
    formatManager.registerBasicFormats();
    currentAudioChoice = static_cast<int>(*currentAudioParam);
    currentAudio = static_cast<SourceAudioType>(currentAudioChoice);        // convert into EnvelopeType enumn
    loadSourceBufferFromBinary(currentAudio);

    
  

}


//==============================================================================
// ** PROCESS BLOCK **
void MyPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();



    // In case we have more outputs than inputs, this code clears any output
    // channels that didn't contain input data, (because these aren't
    // guaranteed to be empty - they may contain garbage).
    // This is here to avoid people getting screaming feedback
    // when they first compile a plugin, but obviously you don't need to keep
    // this code if your algorithm always overwrites all the output channels.
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());
    
    // float* left = buffer.getWritePointer(0);  
    // float* right = buffer.getWritePointer(1);

    // setup variables
    int playMode = static_cast<int>(*playModeParam);
    int grainSizeSamples = *grainSizeParam * getSampleRate() / 1000.0;      //convert the duration of grain size from millisecond to samples
    double interval = 1.0 / *grainDensityParam;        //the interval time for a grain to generate (in seconds)

    const int numSamples = buffer.getNumSamples();
    const double sampleRate = getSampleRate();
    double secondsPerSample = 1.0 / sampleRate;    //sampled intervel time

    float gainVolume = std::pow(10.0f, *grainVolumeParam / 20.0f);       // dB → linear
    int envChoice = static_cast<int>(*envelopTypeParam);
    EnvelopeType envType = static_cast<EnvelopeType>(envChoice);        // convert into EnvelopeType enumn

    int filterMode = static_cast<int>(*filterModeParam);
    int filterType = static_cast<int>(*filterTypeParam);
    float cutoffJitter = (juce::Random::getSystemRandom().nextFloat() * 2.0f - 1.0f) * (*cutoffJitterRangeParam);  // ± cutoff jitter Range
    float grainCutoff = juce::jlimit(20.0f, 20000.0f, *baseCutoffParam + cutoffJitter);
    float resonanceJitter = (juce::Random::getSystemRandom().nextFloat() * 2.0f - 1.0f) * (*resonanceJitterRangeParam);    // ± resonance jitter Range
    float grainResonance = juce::jlimit(0.1f, 10.0f, *baseResonanceParam + resonanceJitter);

    int delayMode = static_cast<int>(*delayModeParam);


    // lock and copy shared_ptr during external processing
    std::shared_ptr<juce::AudioBuffer<float>> bufferCopy;
    {
        std::lock_guard<std::mutex> lock(bufferMutex);
        bufferCopy = sourceBuffer; // Copy a shared_ptr to protect thread-safe
    }

    // security check
    if (!bufferCopy || bufferCopy->getNumSamples() == 0)
    {
        DBG("Source buffer is null or empty, skipping processing.");
        return;  // directly skip this processBlock
    }

    // DSP Loop
    for (int i = 0; i < numSamples; ++i) {
        timeSinceLastGrain += secondsPerSample;   // time to determine whether it is time to generate new particles

        if (timeSinceLastGrain >= interval) {  // the conditon to create a new grain
            timeSinceLastGrain -= interval;    // prepare the timing for the next grain



            int outputStart = (ringBufferWritePos + i) % ringBufferSize;    //the grain will start writing the sound at the i-th sample


            if (bufferCopy->getNumSamples() > grainSizeSamples)
            {
                if (playMode == 0) // pick grains sequentially
                {
                    sourceStart += grainSizeSamples;
                    if (sourceStart >= bufferCopy->getNumSamples() - grainSizeSamples)    // if the sourceStart is over the size of sourece buffer, loop from the begining
                        sourceStart = 0;

                }
                else   // pick grain from random position
                    sourceStart = juce::Random::getSystemRandom().nextFloat() * (bufferCopy->getNumSamples() - grainSizeSamples);    //generate a random starting point source sample buffer

                if (outputStart + grainSizeSamples <= ringOutputBuffer.getNumSamples())
                    // Create a new particle and put it into the grains list
                    activeGrains.push_back(std::make_unique<Grain>(ringOutputBuffer.getNumChannels(), outputStart, sourceStart, grainSizeSamples, envType, filterMode, filterType, sampleRate, grainCutoff, grainResonance, delayMode, *delayTimeParam, *feedbackGainParam, *dryWetParam));
            }
            else {
                DBG("Grain size is too long for sourceBuffer( namely current selectd audio)!");
                return;
            }


        }

        // process all the grains
        for (auto it = activeGrains.begin(); it != activeGrains.end(); ) {
            (*it)->process(ringOutputBuffer, ringBufferSize, bufferCopy, gainVolume);
            //current grain add an audio frame to the position i of the output buffer
            if ((*it)->isDone())
                it = activeGrains.erase(it);              // the grain has been played out, remove it from the list, point to the next one
            else
                ++it;                                    //  point to the next grain
        }

    }

    //Copy the ringOutputBuffer to the buffer of the DAW
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        float* outPtr = buffer.getWritePointer(ch);

        for (int i = 0; i < numSamples; ++i)
        {
            int internalIndex = (ringBufferReadPos + i) % ringBufferSize;
            outPtr[i] = ringOutputBuffer.getSample(ch, internalIndex);
            // DBG("Sample[" << i << "] = " << ringOutputBuffer.getSample(ch, internalIndex));
        }
    }

  

    // Clear the area just read out to prevent the superposition of old data
    for (int ch = 0; ch < ringOutputBuffer.getNumChannels(); ++ch)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            int idx = (ringBufferReadPos + i) % ringBufferSize;
            ringOutputBuffer.setSample(ch, idx, 0.0f);      

        }
    }

    // renew read position of ringBuffer
    ringBufferReadPos = (ringBufferReadPos + numSamples) % ringBufferSize;
    ringBufferWritePos = (ringBufferWritePos + numSamples) % ringBufferSize;


}

/**
* Load sourceBuffer from binary data
*@param type source audio Type
*/
void MyPluginAudioProcessor::loadSourceBufferFromBinary(SourceAudioType type)
{
    const void* data = nullptr;
    int dataSize = 0;
    double sampleRate = getSampleRate();  // get current sampling rate of the plugin


    switch (type)
    {
    case SourceAudioType::Singing:
        data = BinaryData::Singing_wav;
        dataSize = BinaryData::Singing_wavSize;
        break;
    case SourceAudioType::Speaking:
        data = BinaryData::Speaking_wav;
        dataSize = BinaryData::Speaking_wavSize;
        break;
    case SourceAudioType::Violin_Mozart:
        data = BinaryData::Violin_Mozart_wav;
        dataSize = BinaryData::Violin_Mozart_wavSize;
        break;
    case SourceAudioType::Piano_PourIrina:
        data = BinaryData::Piano_PourIrina_wav;
        dataSize = BinaryData::Piano_PourIrina_wavSize;
        break;
    case SourceAudioType::Guitar_String:
        data = BinaryData::Guitar_string_wav;
        dataSize = BinaryData::Guitar_string_wavSize;
        break;
    
    case SourceAudioType::Gong_Hit:
        data = BinaryData::Gong_Hit_wav;
        dataSize = BinaryData::Gong_Hit_wavSize;
        break;
    }

    try {
    std::unique_ptr<juce::MemoryInputStream> inputStream(new juce::MemoryInputStream(data, dataSize, false));
    auto reader = formatManager.createReaderFor(std::move(inputStream));

    if (reader != nullptr)
    {
        auto newBuffer = std::make_shared<juce::AudioBuffer<float>>();
        newBuffer->setSize((int)reader->numChannels, (int)reader->lengthInSamples);
        reader->read(newBuffer.get(), 0, (int)reader->lengthInSamples, 0, true, true);

        // replace the shared source buffer, locking is required
        {
            std::lock_guard<std::mutex> lock(bufferMutex);
            sourceBuffer = newBuffer;
        }
        delete reader;
    }
    else {
        throw std::runtime_error("Failed to create audio reader.");
    }
    }
    catch (const std::exception& e) {
        std::cerr << "Error loading audio data: " << e.what() << std::endl;
    }
    catch (const std::system_error& e) {
        std::cerr << "System error: " << e.what() << std::endl;
    }
}

/**
* called when the UI or DAW changes a certain parameter (i.e. sourceAudio)
* change flag about source Audio
*@param paramID, newValue
*/
void MyPluginAudioProcessor::parameterChanged(const juce::String& paramID, float newValue)
{
    if (paramID == "sourceAudio"){
        int currentChoice = static_cast<int>(*currentAudioParam);
        if (currentChoice != lastSourceAudioChoice)
        {
            requestedAudioChoice = currentChoice;
            shouldReloadSourceBuffer = true;
            lastSourceAudioChoice = currentChoice;  // prevent repeat reload
        }
        DBG("currentAudio changed, flag set to reload buffer, parameterChanged called, paramID =" << paramID);
    }


   
}

/**
* runs in the background threads with a timer,checks whether shouldReloadSourceBuffer is true, if it is, just call loadSourceBufferFromBinary() to load a new audio.
*/
void MyPluginAudioProcessor::timerCallback()
{
    if (shouldReloadSourceBuffer.exchange(false))  // Atomic operation, reset to false
    {
        // Lock it to ensure that no thread reads the sourceBuffer when it is modified
        //std::lock_guard<std::mutex> lock(bufferMutex);

        int currentChoice = static_cast<int>(*currentAudioParam);
        SourceAudioType audioType = static_cast<SourceAudioType>(currentChoice);
        loadSourceBufferFromBinary(audioType);
        DBG("Audio source buffer reloaded,Reload flag detected in timerCallback");
        

        // clear ring buffer to prevent the residue of previous audio
        ringOutputBuffer.clear();
        ringBufferWritePos = 0;
        ringBufferReadPos = 0;

        // reset sourceStart
        sourceStart = 0;
    }
}


//==============================================================================
const juce::String MyPluginAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool MyPluginAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool MyPluginAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool MyPluginAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double MyPluginAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int MyPluginAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int MyPluginAudioProcessor::getCurrentProgram()
{
    return 0;
}

void MyPluginAudioProcessor::setCurrentProgram (int index)
{
}

const juce::String MyPluginAudioProcessor::getProgramName (int index)
{
    return {};
}

void MyPluginAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}



void MyPluginAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool MyPluginAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions, will only
    // load plugins that support stereo bus layouts.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif


//==============================================================================
bool MyPluginAudioProcessor::hasEditor() const
{
    return true;  // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* MyPluginAudioProcessor::createEditor()
{

    //return new MyPluginAudioProcessorEditor (*this);
    DBG("Creating GenericAudioProcessorEditor...");
    return new juce::GenericAudioProcessorEditor(*this);
}

//==============================================================================
void MyPluginAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void MyPluginAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState.get() != nullptr)
    {
        if (xmlState->hasTagName(apvts.state.getType()))
        {
            apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
        }
    }
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MyPluginAudioProcessor();
}
    