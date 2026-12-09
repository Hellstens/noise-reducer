#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DerevProcessor.h"

class DerevEditor : public juce::AudioProcessorEditor
{
public:
    explicit DerevEditor (DerevProcessor&);
    ~DerevEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void setupKnob (juce::Slider&, juce::Label&, const juce::String& name);

    DerevProcessor& proc;
    juce::Slider amountSlider, decaySlider;
    juce::Label amountLabel, decayLabel;
    juce::ToggleButton listenButton { "Listen to removed room" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> amountAttach, decayAttach;
    std::unique_ptr<ButtonAttachment> listenAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DerevEditor)
};
