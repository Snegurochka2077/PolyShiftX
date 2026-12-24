#pragma once

#include <array>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class PedalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PedalLookAndFeel();
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider) override;
};

class PolyShiftXAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit PolyShiftXAudioProcessorEditor (PolyShiftXAudioProcessor&);
    ~PolyShiftXAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void configureKnob (juce::Slider& slider, juce::Label& label,
                        const juce::String& name, const juce::String& suffix,
                        juce::Colour accent);

    PolyShiftXAudioProcessor& audioProcessor;
    PedalLookAndFeel pedalLaf;

    juce::Slider pitchSlider, fineSlider, mixSlider;
    juce::Slider lowCutSlider, highCutSlider, formantSlider, outGainSlider;

    juce::Label pitchLabel, fineLabel, mixLabel;
    juce::Label lowCutLabel, highCutLabel, formantLabel, outGainLabel;

    juce::ComboBox trackingBox;
    juce::ToggleButton preserveBodyToggle { "Preserve Body" };
    juce::TextButton bypassButton { "ENGAGED" };

    std::array<juce::TextButton, 9> octaveButtons; // -4 .. +4

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchAtt, fineAtt, mixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lowCutAtt, highCutAtt, formantAtt, outGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> trackingAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> preserveAtt, bypassAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PolyShiftXAudioProcessorEditor)
};
