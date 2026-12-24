#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "signalsmith-stretch.h"

namespace ParamIDs
{
    inline constexpr const char* semitones       = "semitones";
    inline constexpr const char* fineCents       = "fineCents";
    inline constexpr const char* mix             = "mix";
    inline constexpr const char* lowCut          = "lowCut";
    inline constexpr const char* highCut         = "highCut";
    inline constexpr const char* formantShift    = "formantShift";
    inline constexpr const char* formantPreserve = "formantPreserve";
    inline constexpr const char* outputDb        = "outputDb";
    inline constexpr const char* trackingMode    = "trackingMode";
    inline constexpr const char* bypass          = "bypass";
}

class PolyShiftXAudioProcessor : public juce::AudioProcessor
{
public:
    PolyShiftXAudioProcessor();
    ~PolyShiftXAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.15; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    int getActiveLatencySamples() const noexcept { return activeLatency.load(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    static constexpr int kNumModes = 3;

    juce::AudioProcessorValueTreeState apvts;

    // Three pre-allocated engines for glitch-free, zero-allocation tracking mode switching
    std::array<signalsmith::stretch::SignalsmithStretch<float>, kNumModes> stretchers;
    std::array<int, kNumModes> modeLatencies { 0, 0, 0 };

    // Wet-only tone shaping filters (allocation-free TPT SVFs)
    juce::dsp::StateVariableTPTFilter<float> wetLowCut;
    juce::dsp::StateVariableTPTFilter<float> wetHighCut;

    // Working buffers (no pointer aliasing inside stretch.process)
    juce::AudioBuffer<float> wetInputBuffer;
    juce::AudioBuffer<float> wetOutputBuffer;
    juce::AudioBuffer<float> dryDelayBuffer;

    int maxProcessChunk = 512;
    int ringSize = 1;
    int ringWritePos = 0;
    int activeMode = 0;
    int numActiveChannels = 2;
    double currentSampleRate = 48000.0;

    std::atomic<int> activeLatency { 0 };
    std::atomic<float>* semitonesParam = nullptr;
    std::atomic<float>* fineParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* lowCutParam = nullptr;
    std::atomic<float>* highCutParam = nullptr;
    std::atomic<float>* formantShiftParam = nullptr;
    std::atomic<float>* formantPreserveParam = nullptr;
    std::atomic<float>* outputDbParam = nullptr;
    std::atomic<float>* trackingModeParam = nullptr;
    std::atomic<float>* bypassParam = nullptr;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> bypassWetSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> modeFadeSmoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PolyShiftXAudioProcessor)
};
