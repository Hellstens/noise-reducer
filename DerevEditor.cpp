#include "DerevEditor.h"

DerevEditor::DerevEditor (DerevProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setupKnob (amountSlider, amountLabel, "Amount");
    setupKnob (decaySlider, decayLabel, "Room decay");
    amountSlider.setTextValueSuffix (" %");
    decaySlider.setTextValueSuffix (" s");

    amountAttach = std::make_unique<SliderAttachment> (proc.apvts, "amount", amountSlider);
    decayAttach  = std::make_unique<SliderAttachment> (proc.apvts, "decay", decaySlider);

    addAndMakeVisible (listenButton);
    listenAttach = std::make_unique<ButtonAttachment> (proc.apvts, "listen", listenButton);

    setSize (360, 250);
}

void DerevEditor::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible (s);
    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l);
}

void DerevEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1e2227));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("TST Dereverb", getLocalBounds().removeFromTop (34), juce::Justification::centred);
}

void DerevEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (30);
    auto knobs = r.removeFromTop (150);
    auto left = knobs.removeFromLeft (knobs.getWidth() / 2);
    amountLabel.setBounds (left.removeFromTop (20));
    amountSlider.setBounds (left);
    decayLabel.setBounds (knobs.removeFromTop (20));
    decaySlider.setBounds (knobs);
    r.removeFromTop (8);
    listenButton.setBounds (r.removeFromTop (28));
}
