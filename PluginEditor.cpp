#include "PluginEditor.h"

NoiseReducerEditor::NoiseReducerEditor (NoiseReducerProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setupKnob (reductionSlider, reductionLabel, "Reduction");
    setupKnob (sensitivitySlider, sensitivityLabel, "Sensitivity");
    reductionSlider.setTextValueSuffix (" dB");

    reductionAttach   = std::make_unique<SliderAttachment> (proc.apvts, "reduction", reductionSlider);
    sensitivityAttach = std::make_unique<SliderAttachment> (proc.apvts, "sensitivity", sensitivitySlider);

    addAndMakeVisible (listenButton);
    listenAttach = std::make_unique<ButtonAttachment> (proc.apvts, "listen", listenButton);

    learnButton.setClickingTogglesState (true);
    learnButton.setColour (juce::TextButton::buttonOnColourId, juce::Colours::darkorange);
    learnButton.onClick = [this] { proc.requestLearn (learnButton.getToggleState()); };
    addAndMakeVisible (learnButton);

    clearButton.onClick = [this] { proc.requestClear(); };
    addAndMakeVisible (clearButton);

    statusLabel.setJustificationType (juce::Justification::centred);
    statusLabel.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (statusLabel);

    setSize (380, 300);
    startTimerHz (10);
    timerCallback();
}

NoiseReducerEditor::~NoiseReducerEditor()
{
    stopTimer();
    // Make sure learning does not stay switched on if the window is closed.
    proc.requestLearn (false);
}

void NoiseReducerEditor::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible (s);
    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l);
}

void NoiseReducerEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1e2227));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("TST Noise Reducer", getLocalBounds().removeFromTop (34), juce::Justification::centred);
}

void NoiseReducerEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (30);

    auto knobs = r.removeFromTop (140);
    auto left = knobs.removeFromLeft (knobs.getWidth() / 2);
    reductionLabel.setBounds (left.removeFromTop (20));
    reductionSlider.setBounds (left);
    sensitivityLabel.setBounds (knobs.removeFromTop (20));
    sensitivitySlider.setBounds (knobs);

    r.removeFromTop (6);
    auto row = r.removeFromTop (30);
    learnButton.setBounds (row.removeFromLeft (row.getWidth() * 2 / 3).reduced (2));
    clearButton.setBounds (row.reduced (2));

    r.removeFromTop (4);
    statusLabel.setBounds (r.removeFromTop (22));
    listenButton.setBounds (r.removeFromTop (26));
}

void NoiseReducerEditor::timerCallback()
{
    juce::String text;
    if (proc.isLearning())        text = "Learning... play only the noise, then press Learn again";
    else if (proc.hasProfile())   text = "Using learned noise profile";
    else                          text = "Automatic mode (no profile learned)";
    statusLabel.setText (text, juce::dontSendNotification);

    if (learnButton.getToggleState() != proc.isLearning() && ! proc.isLearning() && ! learnButton.isMouseButtonDown())
        learnButton.setToggleState (false, juce::dontSendNotification);
}
