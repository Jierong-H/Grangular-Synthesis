/*
  ==============================================================================

    FilterSynth.h
    Created: 27 Feb 2025 3:38:54pm
    Author:  Jierong Huang

  ==============================================================================
*/

#pragma once
#include "Oscillator.h"

/**
*Fither Synthesis class
*use saw or square as carrier, pass through IIR filter
*use LFO to modulate the cutoff of the IIR filter
*/
class FilterSynth
{
public:
    /**
    * constructor,set the type of source oscillator
    * needs to be called before setting frequency or using process
    @param type int 0->Square , 1->Triangular 
    */
    FilterSynth(int type)
    {
        oscType = type;
    }

    /**
    * set the sample rate set the sample rate of oscillator and LFO
    * needs to be called before setting frequency or using process
    @param sr samplerate in Hz
    */
    void setSampleRate(float sr)
    {
        sampleRate = sr;
        squareOsc.setSampleRate(sr);
        triOsc.setSampleRate(sr);
        lfo.setSampleRate(sr);
  
    }

    /**
    * set the frequency of carrier and LFO
    @param sourceFreq float frequency in Hz
    @param lfoFreq float frequency in Hz
    */
    void setFrequency(float sourceFreq,float lfoFreq)
    {
        squareOsc.setFrequency(sourceFreq);
        triOsc.setFrequency(sourceFreq);
        lfo.setFrequency(lfoFreq);
    }

    /**
    * set the base and depth of cutoff
    @param base float 
    @param depth float 
    */
    void setCutoffCoeffiecient(float base, float depth)
    {
        cutoffBase = base;
        cutoffDepth = depth;
    }

    /**
    * get the next sample from the oscillator, filtered by IIR, IIR modulated by LFO cutoff
    */
    float process()
    {
        // use LFO to set IIR filter cutoff
        float lfoVal = lfo.process();
        float cutoff = lfoVal * cutoffDepth + cutoffBase;
        filter.setCoefficients(juce::IIRCoefficients::makeLowPass(sampleRate, cutoff, 5.0f));

        // get raw wave output of carrier
        float rawOscOut;
        if (oscType == 0) 
            rawOscOut = squareOsc.process() * 0.5f;
        else 
            rawOscOut = triOsc.process() * 0.5f;

        // filtered by IIR 
        float filteredOsc = filter.processSingleSampleRaw(rawOscOut); 

        // return the filterd wave output
        return filteredOsc;  
    }
private:
    int oscType;            //the type of source oscillator
    SinOsc lfo;             // sine lfo
    SquareOsc squareOsc;    // square oscillator
    TriOsc triOsc;           // triangular oscillator
    juce::IIRFilter filter;   //IIR filter
    float sampleRate;        // sample Rate of filter synthesis

    //=== cutoff coefficient
    float cutoffDepth = 330.0f;
    float cutoffBase = 440.0f;

};
