#include "PluginEditor.h"
#include <cmath>

namespace Palette
{
    const juce::Colour bgTop      = juce::Colour (0xff191d26);
    const juce::Colour bgBottom   = juce::Colour (0xff0e1016);
    const juce::Colour oledBg     = juce::Colour (0xff090c10);
    const juce::Colour cyan       = juce::Colour (0xff27d7ff);
    const juce::Colour amber      = juce::Colour (0xffffab2e);
    const juce::Colour redLed     = juce::Colour (0xffff3b5c);
    const juce::Colour textMain   = juce::Colour (0xffe8eef7);
    const juce::Colour textMuted  = juce::Colour (0xff8a96a8);
    const juce::Colour bezel      = juce::Colour (0xff2f3645);
}

PedalLookAndFeel::PedalLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, Palette::textMain);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, Palette::oledBg);
    setColour (juce::ComboBox::textColourId, Palette::textMain);
    setColour (juce::ComboBox::outlineColourId, Palette::bezel);
    setColour (juce::PopupMenu::backgroundColourId, Palette::bgTop);
    setColour (juce::PopupMenu::textColourId, Palette::textMain);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::cyan.withAlpha (0.25f));
}

void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float pos, float startAngle, float endAngle, juce::Slider& slider)
{
    const float radius = juce::jmin (width, height) * 0.43f;
    const float cx = x + width * 0.5f;
    const float cy = y + height * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const juce::Colour accent = slider.findColour (juce::Slider::rotarySliderFillColourId);

    // Outer track arc
    juce::Path trackArc;
    trackArc.addCentredArc (cx, cy, radius + 5.0f, radius + 5.0f, 0.0f, startAngle, endAngle, true);
    g.setColour (Palette::bezel);
    g.strokePath (trackArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active indicator arc
    juce::Path valueArc;
    valueArc.addCentredArc (cx, cy, radius + 5.0f, radius + 5.0f, 0.0f, startAngle, angle, true);
    g.setColour (accent);
    g.strokePath (valueArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Brushed aluminum knob body
    juce::ColourGradient bodyGrad (juce::Colour (0xff3a4252), cx - radius * 0.6f, cy - radius * 0.6f,
                                   juce::Colour (0xff151921), cx + radius * 0.6f, cy + radius * 0.6f, false);
    g.setGradientFill (bodyGrad);
    g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    g.setColour (juce::Colour (0xff525c70).withAlpha (0.65f));
    g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.2f);

    // Pointer line
    juce::Path pointer;
    const float ptrLen = radius * 0.72f;
    pointer.addRoundedRectangle (-1.8f, -radius + 3.0f, 3.6f, ptrLen * 0.45f, 1.5f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (cx, cy));
    g.setColour (accent);
    g.fillPath (pointer);
}

PolyShiftXAudioProcessorEditor::PolyShiftXAudioProcessorEditor (PolyShiftXAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&pedalLaf);
    setSize (500, 620);

    auto& apvts = audioProcessor.getAPVTS();

    configureKnob (pitchSlider,   pitchLabel,   "PITCH",    " st", Palette::cyan);
    configureKnob (fineSlider,    fineLabel,    "FINE",     " ct", Palette::cyan);
    configureKnob (mixSlider,     mixLabel,     "MIX",      " %",  Palette::amber);
    configureKnob (lowCutSlider,  lowCutLabel,  "LOW-CUT",  " Hz", Palette::cyan);
    configureKnob (highCutSlider, highCutLabel, "HIGH-CUT", " Hz", Palette::cyan);
    configureKnob (formantSlider, formantLabel, "FORMANT",  " st", Palette::amber);
    configureKnob (outGainSlider, outGainLabel, "OUTPUT",   " dB", Palette::textMain);

    pitchAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, ParamIDs::semitones,    pitchSlider);
    fineAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, ParamIDs::fineCents,    fineSlider);
    mixAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, ParamIDs::mix,          mixSlider);
    lowCutAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, ParamIDs::lowCut,       lowCutSlider);
    highCutAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, ParamIDs::highCut,      highCutSlider);
    formantAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, ParamIDs::formantShift, formantSlider);
    outGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, ParamIDs::outputDb,     outGainSlider);

    trackingBox.addItemList ({ "Chord HQ (120 ms)", "Balanced (80 ms)", "Live Fast (45 ms)" }, 1);
    addAndMakeVisible (trackingBox);
    trackingAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, ParamIDs::trackingMode, trackingBox);

    preserveBodyToggle.setColour (juce::ToggleButton::textColourId, Palette::textMain);
    preserveBodyToggle.setColour (juce::ToggleButton::tickColourId, Palette::cyan);
    addAndMakeVisible (preserveBodyToggle);
    preserveAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::formantPreserve, preserveBodyToggle);

    // Quick octave jump buttons: -4 .. +4
    for (int i = 0; i < 9; ++i)
    {
        const int oct = i - 4;
        auto& btn = octaveButtons[i];
        btn.setButtonText ((oct > 0 ? "+" : "") + juce::String (oct));
        btn.setColour (juce::TextButton::buttonColourId, Palette::oledBg);
        btn.setColour (juce::TextButton::textColourOffId, Palette::textMain);
        btn.onClick = [this, oct]
        {
            if (auto* param = audioProcessor.getAPVTS().getParameter (ParamIDs::semitones))
            {
                const float norm = param->convertTo0to1 (static_cast<float> (oct * 12));
                param->beginChangeGesture();
                param->setValueNotifyingHost (norm);
                param->endChangeGesture();
            }
        };
        addAndMakeVisible (btn);
    }

    bypassButton.setClickingTogglesState (true);
    bypassButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2c3340));
    bypassButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3a1d26));
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, ParamIDs::bypass, bypassButton);

    startTimerHz (24);
}

PolyShiftXAudioProcessorEditor::~PolyShiftXAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void PolyShiftXAudioProcessorEditor::configureKnob (juce::Slider& slider, juce::Label& label,
                                                    const juce::String& name, const juce::String& suffix,
                                                    juce::Colour accent)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    slider.setTextValueSuffix (suffix);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    addAndMakeVisible (slider);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    label.setColour (juce::Label::textColourId, Palette::textMuted);
    addAndMakeVisible (label);
}

void PolyShiftXAudioProcessorEditor::timerCallback()
{
    const bool isBypassed = audioProcessor.getAPVTS().getRawParameterValue (ParamIDs::bypass)->load() > 0.5f;
    bypassButton.setButtonText (isBypassed ? "BYPASSED" : "ENGAGED");
    repaint (juce::Rectangle<int> (0, 0, getWidth(), 180));
    repaint (juce::Rectangle<int> (180, 520, 140, 80));
}

void PolyShiftXAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Metallic stompbox chassis
    juce::ColourGradient bg (Palette::bgTop, 0.0f, 0.0f, Palette::bgBottom, 0.0f, static_cast<float> (getHeight()), false);
    g.setGradientFill (bg);
    g.fillAll();

    g.setColour (Palette::bezel);
    g.drawRoundedRectangle (10.0f, 10.0f, getWidth() - 20.0f, getHeight() - 20.0f, 14.0f, 2.0f);

    // Header title
    g.setColour (Palette::textMain);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("POLYSHIFTX", 26, 22, 260, 32, juce::Justification::left);

    g.setColour (Palette::cyan);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText ("POLYPHONIC  ±4 OCT  PHASE-VOCODER", 26, 52, 320, 16, juce::Justification::left);

    // LED indicator
    const bool isBypassed = audioProcessor.getAPVTS().getRawParameterValue (ParamIDs::bypass)->load() > 0.5f;
    const juce::Colour ledCol = isBypassed ? Palette::redLed.withAlpha (0.25f) : Palette::cyan;
    if (!isBypassed)
    {
        g.setColour (Palette::cyan.withAlpha (0.25f));
        g.fillEllipse (getWidth() - 62.0f, 25.0f, 34.0f, 34.0f);
    }
    g.setColour (ledCol);
    g.fillEllipse (getWidth() - 53.0f, 34.0f, 16.0f, 16.0f);
    g.setColour (Palette::bezel);
    g.drawEllipse (getWidth() - 53.0f, 34.0f, 16.0f, 16.0f, 1.5f);

    // OLED Display readout
    const juce::Rectangle<float> oled (26.0f, 80.0f, getWidth() - 52.0f, 84.0f);
    g.setColour (Palette::oledBg);
    g.fillRoundedRectangle (oled, 8.0f);
    g.setColour (Palette::bezel);
    g.drawRoundedRectangle (oled, 8.0f, 1.2f);

    const float st   = audioProcessor.getAPVTS().getRawParameterValue (ParamIDs::semitones)->load();
    const float ct   = audioProcessor.getAPVTS().getRawParameterValue (ParamIDs::fineCents)->load();
    const float mixV = audioProcessor.getAPVTS().getRawParameterValue (ParamIDs::mix)->load();
    const float totalSt = st + ct * 0.01f;
    const float ratio = std::pow (2.0f, totalSt / 12.0f);
    const int octWhole = static_cast<int> (st) / 12;
    const int remSt = static_cast<int> (st) % 12;

    juce::String mainReadout;
    if (remSt == 0 && static_cast<int> (st) != 0)
        mainReadout = (octWhole > 0 ? "+" : "") + juce::String (octWhole) + " OCT";
    else
        mainReadout = (st > 0 ? "+" : "") + juce::String (static_cast<int> (st)) + " st";

    g.setColour (isBypassed ? Palette::textMuted : Palette::cyan);
    g.setFont (juce::FontOptions (36.0f, juce::Font::bold));
    g.drawText (mainReadout, 42, 92, 220, 44, juce::Justification::left);

    g.setColour (Palette::amber);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("MIX " + juce::String (mixV, 0) + "%", 290, 96, 165, 28, juce::Justification::right);

    const int latSamp = audioProcessor.getActiveLatencySamples();
    const float latMs = static_cast<float> (latSamp) * 1000.0f / static_cast<float> (juce::jmax (1.0, audioProcessor.getSampleRate()));
    g.setColour (Palette::textMuted);
    g.setFont (juce::FontOptions (11.5f, juce::Font::plain));
    g.drawText ("RATIO x" + juce::String (ratio, 3) + "   |   PDC " + juce::String (latMs, 1) + " ms (" + juce::String (latSamp) + " smp)",
                42, 138, 410, 18, juce::Justification::left);

    g.setColour (Palette::textMuted);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText ("OCTAVE JUMP", 26, 174, 150, 14, juce::Justification::left);
    g.drawText ("TRACKING ENGINE", 26, 464, 180, 14, juce::Justification::left);
}

void PolyShiftXAudioProcessorEditor::resized()
{
    // Octave quick-select row (-4 to +4)
    const int rowY = 192;
    const int btnW = 46;
    const int gap = 4;
    for (int i = 0; i < 9; ++i)
        octaveButtons[i].setBounds (26 + i * (btnW + gap), rowY, btnW, 28);

    // Top main row: PITCH, FINE, MIX
    pitchLabel.setBounds (46, 236, 120, 16);
    pitchSlider.setBounds (46, 252, 120, 112);

    fineLabel.setBounds (200, 242, 100, 16);
    fineSlider.setBounds (200, 258, 100, 100);

    mixLabel.setBounds (334, 236, 120, 16);
    mixSlider.setBounds (334, 252, 120, 112);

    // Bottom tone row: LOW-CUT, HIGH-CUT, FORMANT, OUTPUT
    const int bY = 382;
    lowCutLabel.setBounds (26, bY - 14, 102, 14);
    lowCutSlider.setBounds (26, bY, 102, 82);

    highCutLabel.setBounds (140, bY - 14, 102, 14);
    highCutSlider.setBounds (140, bY, 102, 82);

    formantLabel.setBounds (254, bY - 14, 102, 14);
    formantSlider.setBounds (254, bY, 102, 82);

    outGainLabel.setBounds (368, bY - 14, 102, 14);
    outGainSlider.setBounds (368, bY, 102, 82);

    // Tracking & body controls
    trackingBox.setBounds (26, 482, 260, 28);
    preserveBodyToggle.setBounds (306, 482, 164, 28);

    // Stompbox footswitch button
    bypassButton.setBounds (180, 534, 140, 56);
}
