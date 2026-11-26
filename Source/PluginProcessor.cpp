#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DelayLine.h"
#include "ReverbLines.h"
#include "Filters.h"
#include "Tape.h"

//==============================================================================
DelayAudioProcessor::DelayAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ), apvts (*this, nullptr, "Parameters", createParameters())
#endif
{
    PropertiesFile::Options options;
    options.applicationName = "Delay-Plugin";
    options.folderName = "lachesis17";
    appProperties.setStorageParameters(options);
}

DelayAudioProcessor::~DelayAudioProcessor()
{
    // juce::File Log("build/Delay_artefacts/Debug/Standalone/feedback.txt"); // log making
    // juce::FileLogger Logger(feedbackLog, "Log Message");
    // Logger.logMessage("Value: " + juce::String(delayTimeLeft));
}

//==============================================================================
const juce::String DelayAudioProcessor::getName() const
{
    return "";
}

bool DelayAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool DelayAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool DelayAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double DelayAudioProcessor::getTailLengthSeconds() const
{
    return ReverbLines::maxDecaySeconds;    // tells host to keep processing after input stops, keeps tails
}

int DelayAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int DelayAudioProcessor::getCurrentProgram()
{
    return 0;
}

void DelayAudioProcessor::setCurrentProgram ([[maybe_unused]] int index)
{
}

const juce::String DelayAudioProcessor::getProgramName ([[maybe_unused]] int index)
{
    return {};
}

void DelayAudioProcessor::changeProgramName ([[maybe_unused]] int index, [[maybe_unused]] const juce::String& newName)
{
}

//==============================================================================
void DelayAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const juce::dsp::ProcessSpec spec{sampleRate, static_cast<juce::uint32>(samplesPerBlock), 2};

    currentSampleRate = getSampleRate();
    leftDelay = std::make_unique<DelayLine>(currentSampleRate);
    rightDelay = std::make_unique<DelayLine>(currentSampleRate);

    //== LOW PASS & HIGH PASS
    filters = std::make_unique<Filters>(currentSampleRate);

    //== REVERB LINES
    reverbLines = std::make_unique<ReverbLines>(currentSampleRate);

    //== TAPE
    leftTape = std::make_unique<Tape>(currentSampleRate);
    rightTape = std::make_unique<Tape>(currentSampleRate);

    //== ONE-POLE FILTER COEFFICIENTS
    coeff = 1.0f - static_cast<float>(std::exp( -1.0f / (0.1f * currentSampleRate)));
    coeff_sml = 1.0f - static_cast<float>(std::exp( -1.0f / (0.01f * currentSampleRate)));
    coeff_lrg = 1.0f - static_cast<float>(std::exp( -1.0f / (0.5f * currentSampleRate)));

    //== SMOOTHING
    leftDelay->resetSmoothedValue(0.7f);
    rightDelay->resetSmoothedValue(0.7f);
    smoothedFeedback.reset(currentSampleRate, 0.005f);
    smoothedDryWet.reset(currentSampleRate, 0.005f);
    smoothedChorus.reset(currentSampleRate, 77.7f);
    smoothedReverb.reset(currentSampleRate, 0.7f);
    smoothedReverbLevel.reset(currentSampleRate, 0.0075f);
    smoothedLowPassMix.reset(currentSampleRate, 0.7f);
    smoothedHighPassMix.reset(currentSampleRate, 0.7f);
    filters->resetSmoothing();

    //== CIRCULAR BUFFER
    leftDelay->makeBuffer();
    rightDelay->makeBuffer();
}


void DelayAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool DelayAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported. In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions, will only load plugins that support stereo bus layouts.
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

void DelayAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, [[maybe_unused]] juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;        // decaying feedback tails turn into denormals

    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    //== BPM
    updateCurrentBPM();

    //== PARAMETERS
    auto chainsettings = getChainSettings(apvts);
    float newFeedbackTime = chainsettings.feedbackTime;
    float newDryWet = chainsettings.dryWet;
    bool dualDelay = chainsettings.dualDelay;
    bool chorus = chainsettings.chorus;
    float newChorusRate = chainsettings.chorusRate;
    bool lowPass = chainsettings.lowPass;
    float newLowPassFreq = chainsettings.lowPassFreq;
    bool highPass = chainsettings.highPass;
    float newHighPassFreq = chainsettings.highPassFreq;
    bool reverb = chainsettings.reverb;
    float newReverbLevel = chainsettings.reverbLevel;
    bool tape = chainsettings.tape;
    float newTapeDrive = chainsettings.tapeDrive;
    float newDelayTimeLeft = chainsettings.delayTimeLeft;
    float newDelayTimeRight = dualDelay ? chainsettings.delayTimeRight : chainsettings.delayTimeLeft;

    //== TOGGLE MIXES
    toggleButtonStateMixes(lowPass, highPass, chorus, reverb);

    //== COEFFICIENTS
    if (newLowPassFreq != filters->lastLowPassFreq)
        filters->updateLowPassFilter(newLowPassFreq, coeff);

    if (newHighPassFreq != filters->lastHighPassFreq)
        filters->updateHighPassFilter(newHighPassFreq, coeff);

    //== CHORUS RATE
    if (newChorusRate != chorusRate)
        chorusRate = newChorusRate;

    //== TAPE     (smoothed inside each Tape)
    leftTape->setTargets(tape, newTapeDrive);
    rightTape->setTargets(tape, newTapeDrive);

    //== SMOOTHING
    smoothedFeedback.setTargetValue(newFeedbackTime);
    feedbackTime = applyOnePoleFilter(smoothedFeedback.getCurrentValue(), smoothedFeedback.getNextValue(), coeff_sml);

    smoothedReverbLevel.setTargetValue(newReverbLevel);

    //== MIXING & BYPASS
    dryWetLeft = setDryWetMix(newDelayTimeLeft, dryWet, newDryWet, smoothedDryWet);
    dryWetRight = setDryWetMix(newDelayTimeRight, dryWet, newDryWet, smoothedDryWet);

    //== INPUT METER
    inputSignalLevels.updateLevels(buffer, getTotalNumInputChannels());

    //== PROCESSING LOOP
    for (int channel = 0; channel < numChannels; ++channel)
    {
    const float* inData = buffer.getReadPointer(channel);
    float* outData = buffer.getWritePointer(channel);

        for (int sample = 0; sample < numSamples; ++sample)
        {
            if (channel == 0) //== LEFT CHANNEL
            {
                //== CHORUS & DELAY
                smoothedChorus.skip(sample);
                float newDelay = applyChorus(sample, smoothedChorus.getCurrentValue(), *leftDelay, newDelayTimeLeft);
                leftDelay->updateDelayTime(newDelay);

                float delayedSample = leftDelay->readBufferDelayedSample();

                //== TAPE SATURATION     (before filters so they smooth fuzz)
                delayedSample = leftTape->applySaturation(delayedSample);

                //== LOW PASS
                currentLowPassMix = smoothedLowPassMix.getNextValue();
                float lowPassSample = filters->processLowFilter(true, delayedSample);
                delayedSample = (1.0f - currentLowPassMix) * delayedSample + currentLowPassMix * lowPassSample;

                //== HIGH PASS
                currentHighPassMix = smoothedHighPassMix.getNextValue();
                float highPassSample = filters->processHighFilter(true, delayedSample);
                delayedSample = (1.0f - currentHighPassMix) * delayedSample + currentHighPassMix * highPassSample;

                //== GENERAL LOW PASS
                delayedSample = filters->processGeneralLowFilter(true, delayedSample);

                //== MIXING
                leftDelay->writeDelayBuffer(inData[sample], feedbackTime, delayedSample);
                float wetScale = (1.0f - dryWetLeft) + dryWetLeft * 0.5f;  // making this to control the volume changes when mixing dry/wet signals
                outData[sample] = wetScale * inData[sample] + dryWetLeft * delayedSample;  // dry / wet   //outData[sample] = delayedSample; // 100% wet  // outData[sample] = (1.0f - dryWet) * inData[sample] + dryWet * delayedSample; // original
                leftDelay->updateWriteIndex();
            }
            else if (channel == 1) //== RIGHT CHANNEL
            {
                //== CHORUS & DELAY
                smoothedChorus.skip(sample);
                float newDelay = applyChorus(sample, smoothedChorus.getCurrentValue(), *rightDelay, newDelayTimeRight);
                rightDelay->updateDelayTime(newDelay);

                float delayedSample = rightDelay->readBufferDelayedSample();

                //== TAPE SATURATION
                delayedSample = rightTape->applySaturation(delayedSample);

                //== LOW PASS
                currentLowPassMix = smoothedLowPassMix.getNextValue();
                float lowPassSample = filters->processLowFilter(false, delayedSample);
                delayedSample = (1.0f - currentLowPassMix) * delayedSample + currentLowPassMix * lowPassSample;

                //== HIGH PASS
                currentHighPassMix = smoothedHighPassMix.getNextValue();
                float highPassSample = filters->processHighFilter(false, delayedSample);
                delayedSample = (1.0f - currentHighPassMix) * delayedSample + currentHighPassMix * highPassSample;

                ///== GENERAL LOW PASS
                delayedSample = filters->processGeneralLowFilter(false, delayedSample);

                //== MIXING
                rightDelay->writeDelayBuffer(inData[sample], feedbackTime, delayedSample);
                float wetScale = (1.0f - dryWetRight) + dryWetRight * 0.5f;
                outData[sample] = wetScale * inData[sample] + dryWetRight * delayedSample;
                rightDelay->updateWriteIndex();
            }
        }
    }

    //== REVERB     (after delay loop so L/R go through together)
    const bool reverbOff = ! reverb && ! smoothedReverb.isSmoothing();
    if (reverbOff && ! reverbCleared)
    {
        reverbLines->reset();
        reverbCleared = true;
    }

    if (numChannels > 0 && ! reverbOff)
    {
        reverbCleared = false;

        float* left = buffer.getWritePointer(0);
        float* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;

        for (int sample = 0; sample < numSamples; ++sample)
        {
            reverbLevel = smoothedReverbLevel.getNextValue();
            currentReverbMix = smoothedReverb.getNextValue();
            float wetReverb = (1.0f - reverbLevel) + reverbLevel * 0.5f;

            float reverbLeft = 0.f;
            float reverbRight = 0.f;
            reverbLines->applyReverb(left[sample], right != nullptr ? right[sample] : left[sample], reverbLeft, reverbRight);

            float combinedReverb = wetReverb * left[sample] + reverbLevel * reverbLeft;
            left[sample] = (1.0f - currentReverbMix) * left[sample] + currentReverbMix * combinedReverb;

            if (right != nullptr)
            {
                combinedReverb = wetReverb * right[sample] + reverbLevel * reverbRight;
                right[sample] = (1.0f - currentReverbMix) * right[sample] + currentReverbMix * combinedReverb;
            }
        }
    }

    //== OUTPUT METER
    outputSignalLevels.updateLevels(buffer, numChannels);
}

//==============================================================================
bool DelayAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* DelayAudioProcessor::createEditor()
{
    return new DelayAudioProcessorEditor (*this);
    // return new juce::GenericAudioProcessorEditor(*this);
}

//==============================================================================
void DelayAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::MemoryOutputStream mos(destData, true);
    apvts.state.writeToStream(mos);
}

void DelayAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto tree = juce::ValueTree::readFromData(data, sizeInBytes);
    if (tree.isValid())
    {
        apvts.replaceState(tree);
    }
}

[[nodiscard]] float DelayAudioProcessor::applyChorus(int sample, float currentMixValue, DelayLine& delayLine, float newDelayTime)
{
    chorusModulation = chorusDepth * static_cast<float>(std::sin(2.0f * juce::MathConstants<float>::pi * chorusRate * sample / currentSampleRate + chorusPhase));
    chorusPhase += 2.0f * static_cast<float>(juce::MathConstants<float>::pi * chorusRate / currentSampleRate);
    chorusPhase = std::fmod(chorusPhase, 2.0f * juce::MathConstants<float>::pi);
    if (chorusPhase < 0)
    {
        chorusPhase += 2.0f * juce::MathConstants<float>::pi;
    }

    if (newDelayTime != delayLine.getSmoothedCurrent() && newDelayTime != 0.f)
    {
        delayLine.setNewTarget(newDelayTime + chorusModulation); // target + chorus + large ramp = yes
    }
    else
    {
        delayLine.setNewTarget(newDelayTime);
    }

    float delayedSample = delayLine.getCurrentDelayTime();
    delayedSample = applyOnePoleFilter(delayedSample, delayLine.getSmoothedNext(), coeff_sml); // need to apply chorus to sample after this, even though it pops

    if (newDelayTime != 0.f) // bypass chorus even when enabled
    {
        delayedSample += chorusModulation * currentMixValue;
    }

    return delayedSample;
}

[[nodiscard]] float DelayAudioProcessor::applyOnePoleFilter(float current, float next, float coefficient)
{
    return next + ((next - current) * coefficient);
}

void DelayAudioProcessor::toggleButtonStateMixes(bool lowPass, bool highPass, bool chorus, bool reverb)
{
    targetLowPassMix = lowPass ? 1.0f : 0.0f;
    targetHighPassMix = highPass ? 1.0f : 0.0f;
    targetChorusMix = chorus ? 1.0f : 0.0f;
    targetReverbMix = reverb ? 1.0f : 0.0f;
    smoothedLowPassMix.setTargetValue(targetLowPassMix);
    smoothedHighPassMix.setTargetValue(targetHighPassMix);
    smoothedChorus.setTargetValue(targetChorusMix);
    smoothedReverb.setTargetValue(targetReverbMix);
}

[[nodiscard]] float DelayAudioProcessor::setDryWetMix(float newDelayTime, float drywet, float newDryWet, SmoothedValue<float, ValueSmoothingTypes::Linear>& smoothedwrywet)
{
    smoothedwrywet.setTargetValue(newDelayTime == 0.f ? 0.f : newDryWet);
    return applyOnePoleFilter(drywet, smoothedwrywet.getNextValue(), newDelayTime == 0.f ? coeff_lrg : coeff_sml);
}

void DelayAudioProcessor::updateCurrentBPM()
{
    if (AudioPlayHead* playhead = getPlayHead())
        if (auto position = playhead->getPosition())        // empty if host gives no position
            if (auto bpm = position->getBpm())              // empty if host gives no tempo
                currentBPM.store(static_cast<float>(*bpm));
}

ChainSettings getChainSettings(juce::AudioProcessorValueTreeState& apvts) {
    ChainSettings settings;

    settings.delayTimeLeft = apvts.getRawParameterValue("Delay Left")->load();
    settings.delayTimeRight = apvts.getRawParameterValue("Delay Right")->load();
    settings.feedbackTime = apvts.getRawParameterValue("Feedback")->load();
    settings.dryWet = apvts.getRawParameterValue("Dry Wet")->load();
    settings.dualDelay = apvts.getRawParameterValue("Dual Delay")->load() > 0.5f;
    settings.chorus = apvts.getRawParameterValue("Chorus")->load() > 0.5f;
    settings.chorusRate = apvts.getRawParameterValue("Chorus Rate")->load();
    settings.lowPass = apvts.getRawParameterValue("Low Pass")->load() > 0.5f;
    settings.lowPassFreq = apvts.getRawParameterValue("Low Pass Freq")->load();
    settings.highPassFreq = apvts.getRawParameterValue("High Pass Freq")->load();
    settings.highPass = apvts.getRawParameterValue("High Pass")->load() > 0.5f;
    settings.reverb = apvts.getRawParameterValue("Reverb")->load() > 0.5f;
    settings.reverbLevel = apvts.getRawParameterValue("Reverb Level")->load();
    settings.tape = apvts.getRawParameterValue("Tape")->load() > 0.5f;
    settings.tapeDrive = apvts.getRawParameterValue("Tape Drive")->load();

    return settings;
}

juce::AudioProcessorValueTreeState::ParameterLayout DelayAudioProcessor::createParameters()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // juce::StringArray noteStringArray;
    // std::vector<juce::String> divArray = {"1/64", "1/64D", "1/32", "1/32D", "1/16", "1/16D", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/2D", "1/1"};
    // for (const auto& div : divArray) {
    //     noteStringArray.add(div);
    // }

    params.push_back(std::make_unique<juce::AudioParameterInt>("Delay Left", "Delay Left", 0, 2000, 320));
    params.push_back(std::make_unique<juce::AudioParameterInt>("Delay Right", "Delay Right", 0, 2000, 320));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("Feedback", "Feedback", juce::NormalisableRange<float>(0.f, 1.f, 0.01f, 1.f), 0.25f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("Dry Wet", "Dry Wet", juce::NormalisableRange<float>(0.f, 1.f, 0.02f, 1.f), 0.5f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("Dual Delay", "Dual Delay", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>("Chorus", "Chorus", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("Chorus Rate", "Chorus Rate", juce::NormalisableRange<float>(0.1f, 3.f, 0.01f, 1.f), 0.45f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("Low Pass", "Low Pass", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("Low Pass Freq", "Low Pass Freq", juce::NormalisableRange<float>(20.f, 7000.f, 1.f, 0.25f), 2000.f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("High Pass", "High Pass", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("High Pass Freq", "High Pass Freq", juce::NormalisableRange<float>(20.f, 1000.f, 1.f, 0.25f), 500.f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("Reverb", "Reverb", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("Reverb Level", "Reverb Level", juce::NormalisableRange<float>(0.f, 1.f, 0.02f, 1.f), 0.5f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("Tape", "Tape", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("Tape Drive", "Tape Drive", juce::NormalisableRange<float>(0.f, 1.f, 0.01f, 1.f), 0.5f));

    //params.push_back(std::make_unique<juce::AudioParameterChoice>("Divisions", "Divisions", noteStringArray, 0));

    return { params.begin(), params.end() };
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DelayAudioProcessor();
}
