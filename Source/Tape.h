#pragma once

#include "PluginProcessor.h"

//==============================================================================
// tape character for one delay side (one per side, like DelayLine)
// saturation sits in the feedback loop so each repeat squashes a bit more
//==============================================================================

class Tape {
public:
    //== TAPE SETTINGS
    static constexpr float maxDrive = 6.0f;     // drive at full, higher = repeats squash and fuzz sooner

    explicit Tape(double sampleRate) : currentSampleRate(sampleRate)
    {
        resetSmoothing();
    }

    void resetSmoothing()
    {
        smoothedTapeMix.reset(currentSampleRate, 0.7f);
        smoothedDrive.reset(currentSampleRate, 0.005f);
        smoothedDrive.setCurrentAndTargetValue(1.0f);   // drive 0 = divide by 0 = NaN in feedback
    }

    // knob 0-1 -> drive 1 to maxDrive
    void setTargets(bool tape, float driveKnob)
    {
        smoothedTapeMix.setTargetValue(tape ? 1.0f : 0.0f);
        smoothedDrive.setTargetValue(1.0f + driveKnob * (maxDrive - 1.0f));
    }

    // tanh soft clip, divided by drive so quiet repeats keep level and feedback stays in control
    float applySaturation(float sample)
    {
        currentTapeMix = smoothedTapeMix.getNextValue();
        const float drive = smoothedDrive.getNextValue();
        const float saturatedSample = std::tanh(drive * sample) / drive;
        return (1.0f - currentTapeMix) * sample + currentTapeMix * saturatedSample;
    }

private:
    double currentSampleRate;
    juce::LinearSmoothedValue<float> smoothedTapeMix, smoothedDrive;

    // dont uninit floats since they can hold NaN (do not want in feedback!)
    float currentTapeMix = 0.f;
};
