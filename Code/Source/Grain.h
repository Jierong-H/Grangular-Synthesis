/*
  ==============================================================================

    Grain.h
    Created: 19 Apr 2025 3:31:32pm
    Author:  s2738272

  ==============================================================================
*/

#pragma once
#include <JuceHeader.h>
#include <juce_dsp/juce_dsp.h>
#include <iostream>
#include "Delay.h"
#include <atomic>
#include <memory>


// add Evelope Type enum class
enum class EnvelopeType
{
    Flat = 0,
    Hann,
    Hamming,
    Triangular,
    Sine,
    Blackman,
    Gaussian,
    Exponential,
    InverseExponential,
    Random
};


class Grain 
{
public:
    Grain(int outputChannelNum, int outputStart, int sourceStart, int grainSizeSamples, EnvelopeType envelopeType, int fMode, int fType, double SR, float cutoff, float resonance, int dMode, float delayTime, float feedback, float dryWet)
    {
        outputStartSample = outputStart;
        sourceStartSample = sourceStart;
        grainSizeInSamples = grainSizeSamples;
        

        //generate envelope
        generateEnvelope(envelopeType, grainSizeSamples);

        // set filter parameter
        filterMode = fMode;
        filterType = fType;
        sampleRate = SR;
        filterCutoff = cutoff;
        filterResonance = resonance;
        grainFilters.clear();
        grainFilters.resize(outputChannelNum); 

        for (int ch = 0; ch < grainFilters.size(); ++ch) {
            grainFilters[ch] = std::make_unique<juce::IIRFilter>();
            if (filterType == 0)
                grainFilters[ch]->setCoefficients(juce::IIRCoefficients::makeLowPass(sampleRate, filterCutoff, filterResonance));
            else if (filterType == 1)
                grainFilters[ch]->setCoefficients(juce::IIRCoefficients::makeHighPass(sampleRate, filterCutoff, filterResonance));
            else
                grainFilters[ch]->setCoefficients(juce::IIRCoefficients::makeBandPass(sampleRate, filterCutoff, filterResonance));
        }

        // set delay parameter
        delayMode = dMode;
        delay.setSize(sampleRate);
        delay.setDelayTimeInSamples(sampleRate * delayTime);
        delay.setFeedbackAndDrywet(feedback, dryWet);
      
       
    }
   
    //Generate envolope function
    void generateEnvelope(EnvelopeType envelopeType, int grainSizeSamples)
    {

        envelope.resize(grainSizeSamples);

   
        for (int i = 0; i < grainSizeSamples; ++i) 
        {

            float p = static_cast<float>(i) / (grainSizeSamples - 1);    // convert sample counter into phase counter

            switch (envelopeType)
            {
            case EnvelopeType::Flat:
                envelope[i] = 1;
                break;

            case EnvelopeType::Hann:
                envelope[i] = 0.5f * (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi * p));
                break;

            case EnvelopeType::Hamming:
                envelope[i] = 0.54f - 0.46f * std::cos(2.0f * juce::MathConstants<float>::pi * p);
                break;

            case EnvelopeType::Triangular:
                envelope[i] = 2 * (0.25f - fabsf(p - 0.5f));
                break;

            case EnvelopeType::Sine:
                envelope[i] = std::sin(juce::MathConstants<float>::pi * p);
                break;

            case EnvelopeType::Blackman:
                envelope[i] = 0.42f
                    - 0.5f * std::cos(2.0f * juce::MathConstants<float>::pi * p)
                    + 0.08f * std::cos(4.0f * juce::MathConstants<float>::pi * p);
                break;

            case EnvelopeType::Gaussian: {
                float sigma = 0.4f;
                float center = 0.5f;
                envelope[i] = std::exp(-0.5f * std::pow((p - center) / sigma, 2));
                break;
            }
            case EnvelopeType::Exponential:
                envelope[i] = std::exp(-5.0f * p);             // decay fast
                break;

            case EnvelopeType::InverseExponential:
                envelope[i] = std::exp(5.0f * (p - 1.0f));      // grow fast at end
                break;


            case EnvelopeType::Random:
                envelope[i] = juce::Random::getSystemRandom().nextFloat();
                break;
            };
        };
    };




    /*
    * outputBuffer：buffer used to output（to mix the grain sound）
    * sourceBuffer：store source audio
    * gain : grain volume
    */
    void process(juce::AudioBuffer<float>& outputBuffer,int bufferSize, std::shared_ptr<juce::AudioBuffer<float>> sourceBuffer, float gain)
    {
       
       
        if (currentSample >= grainSizeInSamples) return;   // grain has completed its life cycle, no further processing carried out.

        
        
        int readIndex = static_cast<int>(sourceStartSample + currentSample);
        if (readIndex >= sourceBuffer->getNumSamples()) {
            currentSample = grainSizeInSamples;     // mark as done
            return;    //border protection
        }

        int writeIndex = (outputStartSample + currentSample) % bufferSize;
       
        float env = envelope[currentSample];

        //read from the corresponding channel of sourceBuffer, corresponding sampling position
        for (int ch = 0; ch < outputBuffer.getNumChannels(); ++ch) {
            float val = sourceBuffer->getSample(ch % sourceBuffer->getNumChannels(), readIndex);   
            
            if (filterMode == 1 && grainFilters[ch]) // add filter effect to grain
                 val = grainFilters[ch]->processSingleSampleRaw(val);     // Apply filter to process a single sampl

            if (delayMode == 1)  // add delay effect to grain
                val = delay.process(val);

            outputBuffer.addSample(ch, writeIndex, val * gain *env);    // Mix the processed sample into the output buffer
            
        }

        ++currentSample;
  

    };

    // to see whether this gran has finished
    bool isDone() const
    {
        return currentSample >= grainSizeInSamples;
    };

private:
   

    int outputStartSample;        // the start position in the outputBuffer the grain write 
    int sourceStartSample;       // the start position in the sourceBuffer the grain read 
    int grainSizeInSamples;      // How many samples grain size have
    int currentSample = 0;      // How many samples has the grain played

    // add envolop to grain
    std::vector<float> envelope;

    // add filter to grain or not
    std::vector<std::unique_ptr<juce::IIRFilter>> grainFilters;     //IIR filter pointer vector;
    int filterMode = 0;             //0->no filter,1-> filter to per grain
    int filterType = 0;             //0->Low pass,1-> high pass ,2-> band pass
    double sampleRate;
    float filterCutoff;
    float filterResonance;

    // add delay to output
    int delayMode = 0;             //0->no delay,1-> delay effect to per grain
    Delay delay;

};

