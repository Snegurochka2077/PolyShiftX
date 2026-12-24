#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>

PolyShiftXAudioProcessor::PolyShiftXAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    semitonesParam       = apvts.getRawParameterValue (ParamIDs::semitones);
    fineParam            = apvts.getRawParameterValue (ParamIDs::fineCents);
    mixParam             = apvts.getRawParameterValue (ParamIDs::mix);
    lowCutParam          = apvts.getRawParameterValue (ParamIDs::lowCut);
    highCutParam         = apvts.getRawParameterValue (ParamIDs::highCut);
    formantShiftParam    = apvts.getRawParameterValue (ParamIDs::formantShift);
    formantPreserveParam = apvts.getRawParameterValue (ParamIDs::formantPreserve);
    outputDbParam        = apvts.getRawParameterValue (ParamIDs::outputDb);
    trackingModeParam    = apvts.getRawParameterValue (ParamIDs::trackingMode);
    bypassParam          = apvts.getRawParameterValue (ParamIDs::bypass);
}

juce::AudioProcessorValueTreeState::ParameterLayout PolyShiftXAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID (ParamIDs::semitones, 1), "Pitch (st)", -48, 48, -12));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (ParamIDs::fineCents, 1), "Fine Tune (cents)",
        juce::NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (ParamIDs::mix, 1), "Mix (%)",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f));

    auto lowRange = juce::NormalisableRange<float> (20.0f, 400.0f, 0.5f);
    lowRange.setSkewForCentre (90.0f);
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (ParamIDs::lowCut, 1), "Wet Low-Cut (Hz)", lowRange, 60.0f));

    auto highRange = juce::NormalisableRange<float> (1000.0f, 20000.0f, 1.0f);
    highRange.setSkewForCentre (5000.0f);
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (ParamIDs::highCut, 1), "Wet High-Cut (Hz)", highRange, 16000.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (ParamIDs::formantShift, 1), "Formant (st)",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID (ParamIDs::formantPreserve, 1), "Preserve Body", false));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (ParamIDs::outputDb, 1), "Output Gain (dB)",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID (ParamIDs::trackingMode, 1), "Tracking Mode",
        juce::StringArray { "Chord HQ (120 ms)", "Balanced (80 ms)", "Live Fast (45 ms)" }, 0));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID (ParamIDs::bypass, 1), "Bypass", false));

    return { params.begin(), params.end() };
}

bool PolyShiftXAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn == juce::AudioChannelSet::mono() && mainOut == juce::AudioChannelSet::mono())
        return true;
    if (mainIn == juce::AudioChannelSet::stereo() && mainOut == juce::AudioChannelSet::stereo())
        return true;
    if (mainIn == juce::AudioChannelSet::mono() && mainOut == juce::AudioChannelSet::stereo())
        return true;

    return false;
}

void PolyShiftXAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    numActiveChannels = juce::jlimit (1, 2, std::max (getTotalNumInputChannels(), 1));
    maxProcessChunk   = std::max (512, samplesPerBlock);

    // 3 tracking windows: Chord HQ (best low-end & dense chord resolution), Balanced, Live Fast
    const std::array<double, kNumModes> blockSecs    { 0.120, 0.080, 0.045 };
    const std::array<double, kNumModes> intervalSecs { 0.030, 0.020, 0.011 };

    int maxLatency = 0;
    for (int m = 0; m < kNumModes; ++m)
    {
        const int blockSamples    = std::max (256, static_cast<int> (std::round (sampleRate * blockSecs[m])));
        const int intervalSamples = std::max (64,  static_cast<int> (std::round (sampleRate * intervalSecs[m])));

        stretchers[m].configure (numActiveChannels, blockSamples, intervalSamples);
        stretchers[m].reset();
        modeLatencies[m] = stretchers[m].inputLatency() + stretchers[m].outputLatency();
        maxLatency = std::max (maxLatency, modeLatencies[m]);
    }

    activeMode = juce::jlimit (0, kNumModes - 1, static_cast<int> (trackingModeParam->load()));
    const int currentLatency = modeLatencies[activeMode];
    activeLatency.store (currentLatency);
    setLatencySamples (currentLatency);

    wetInputBuffer.setSize (numActiveChannels, maxProcessChunk, false, true, true);
    wetOutputBuffer.setSize (numActiveChannels, maxProcessChunk, false, true, true);

    ringSize = maxLatency + 4096;
    dryDelayBuffer.setSize (numActiveChannels, ringSize, false, true, true);
    dryDelayBuffer.clear();
    ringWritePos = 0;

    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32> (maxProcessChunk),
                                  static_cast<juce::uint32> (numActiveChannels) };
    wetLowCut.prepare (spec);
    wetLowCut.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    wetLowCut.setResonance (0.70710678f);
    wetLowCut.reset();

    wetHighCut.prepare (spec);
    wetHighCut.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    wetHighCut.setResonance (0.70710678f);
    wetHighCut.reset();

    mixSmoothed.reset (sampleRate, 0.02);
    outGainSmoothed.reset (sampleRate, 0.02);
    bypassWetSmoothed.reset (sampleRate, 0.015);
    modeFadeSmoothed.reset (sampleRate, 0.015);

    mixSmoothed.setCurrentAndTargetValue (mixParam->load() * 0.01f);
    outGainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputDbParam->load()));
    bypassWetSmoothed.setCurrentAndTargetValue (bypassParam->load() > 0.5f ? 0.0f : 1.0f);
    modeFadeSmoothed.setCurrentAndTargetValue (1.0f);
}

void PolyShiftXAudioProcessor::releaseResources()
{
    dryDelayBuffer.clear();
}

void PolyShiftXAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalIn  = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    if (totalIn == 0 || numSamples == 0)
        return;

    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int requestedMode = juce::jlimit (0, kNumModes - 1, static_cast<int> (trackingModeParam->load()));
    if (requestedMode != activeMode)
    {
        activeMode = requestedMode;
        stretchers[activeMode].reset();
        modeFadeSmoothed.setCurrentAndTargetValue (0.0f);
        modeFadeSmoothed.setTargetValue (1.0f);

        const int newLatency = modeLatencies[activeMode];
        activeLatency.store (newLatency);
        juce::MessageManager::callAsync ([safeThis = juce::Component::SafePointer<juce::Component>(), this, newLatency]
        {
            juce::ignoreUnused (safeThis);
            setLatencySamples (newLatency);
        });
    }

    const int latency = modeLatencies[activeMode];
    const float rawSemitones = semitonesParam->load() + (fineParam->load() * 0.01f);
    const float totalSemitones = juce::jlimit (-48.0f, 48.0f, rawSemitones);
    const bool preserveBody = formantPreserveParam->load() > 0.5f;
    const float formantMult = std::pow (2.0f, formantShiftParam->load() / 12.0f);

    auto& engine = stretchers[activeMode];
    engine.setTransposeSemitones (totalSemitones, 0.0f);
    engine.setFormantFactor (formantMult, preserveBody);

    const float nyquistLimit = static_cast<float> (currentSampleRate * 0.45);
    wetLowCut.setCutoffFrequency  (juce::jlimit (20.0f, nyquistLimit, lowCutParam->load()));
    wetHighCut.setCutoffFrequency (juce::jlimit (100.0f, nyquistLimit, highCutParam->load()));

    mixSmoothed.setTargetValue (mixParam->load() * 0.01f);
    outGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outputDbParam->load()));
    bypassWetSmoothed.setTargetValue (bypassParam->load() > 0.5f ? 0.0f : 1.0f);

    const int procChannels = std::min (numActiveChannels, totalIn);

    int offset = 0;
    while (offset < numSamples)
    {
        const int chunk = std::min (maxProcessChunk, numSamples - offset);

        // Copy input into non-aliasing wet input buffer & dry latency ring buffer
        for (int ch = 0; ch < procChannels; ++ch)
        {
            const float* src = buffer.getReadPointer (ch, offset);
            wetInputBuffer.copyFrom (ch, 0, src, chunk);
        }

        // Run polyphonic phase-vocoder pitch shift
        float* const* inPtrs  = wetInputBuffer.getArrayOfWritePointers();
        float* const* outPtrs = wetOutputBuffer.getArrayOfWritePointers();
        engine.process (inPtrs, chunk, outPtrs, chunk);

        // Per-sample filter, latency-aligned dry/wet mix, bypass crossfade & output gain
        for (int i = 0; i < chunk; ++i)
        {
            const float mixVal     = mixSmoothed.getNextValue();
            const float outGainVal = outGainSmoothed.getNextValue();
            const float activeWet  = bypassWetSmoothed.getNextValue() * modeFadeSmoothed.getNextValue();
            const float effWet     = mixVal * activeWet;
            const float effDry     = 1.0f - effWet;

            int readPos = ringWritePos - latency;
            if (readPos < 0)
                readPos += ringSize;

            for (int ch = 0; ch < procChannels; ++ch)
            {
                const float dryIn = wetInputBuffer.getSample (ch, i);
                dryDelayBuffer.setSample (ch, ringWritePos, dryIn);
                const float dryAligned = dryDelayBuffer.getSample (ch, readPos);

                float wetSample = wetOutputBuffer.getSample (ch, i);
                wetSample = wetLowCut.processSample (ch, wetSample);
                wetSample = wetHighCut.processSample (ch, wetSample);

                const float mixed = (dryAligned * effDry + wetSample * effWet) * outGainVal;
                buffer.setSample (ch, offset + i, mixed);
            }

            if (++ringWritePos >= ringSize)
                ringWritePos = 0;
        }

        // If host feeds mono into stereo bus, duplicate L to R
        if (procChannels == 1 && totalOut >= 2)
            buffer.copyFrom (1, offset, buffer, 0, offset, chunk);

        offset += chunk;
    }
}

void PolyShiftXAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void PolyShiftXAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessorEditor* PolyShiftXAudioProcessor::createEditor()
{
    return new PolyShiftXAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PolyShiftXAudioProcessor();
}
