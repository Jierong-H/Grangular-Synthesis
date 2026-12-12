# Grangular-Synthesis
This project aims to allows the user to load pre-defined audio and manipulate them in real time using DAW automation or various parameters. By adjusting parameters settings of each grain, users can creatively reshape the original audio in a wide variety of ways. 
The main goals of the project are:
1. To build a granular synthesis engine using JUCE, capable of processing audio from preloaded binary samples in real time.
2. To provide user control over key parameters of grain property, including Play mode (sequential or random), Grain size, Grain density, 
3. To design and implement a flexible envelope choice with different shaping types such as: Hann, Hamming, Triangular, Blackman, Gaussian,  Exponential, InverseExponential, Sine, Random
4. To add per-grain filtering and delay effects to give each grain its own character and depth.
5. To include switches so users can turn filtering and delay effects on or off as needed.
6. To offer multiple filter types, and support randomized cutoff jitter, making each grain sound slightly different for richer textures.



## Code Reference

1. Delay Class & Oscillator Class 
The implementation of the Delay and Oscillator classes is based on code provided by Tom Mudd in the Audio Programming lecture materials. These components were used as references for implementing Delay Effect to the grain.
2.Parameter Tree & BinaryData Access
The design and construction of the parameter tree (AudioProcessorValueTreeState) and the method for accessing embedded binary audio resources (BinaryData) were also adapted from example code shared in Tom Mudd's lecture examples video.

# Audio Resources

The original audio samples used during development
were provided through university coursework.

They are not included in this repository because
their redistribution permissions have not been verified.

Please provide your own audio samples for testing.

## Copyright

Copyright © 2026 Jierong-H.

All rights reserved.

This repository is published for portfolio
and educational viewing purposes only.

No permission is granted to use, modify,
or redistribute this code without prior
written permission.
