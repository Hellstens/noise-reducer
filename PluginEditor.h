#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class NoiseReducerEditor : public juce::AudioProcessorEditor,
                           private juce::Timer
{
public:
    explicit NoiseReducerEditor (NoiseReducerProcessor&);
    ~NoiseReducerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider&, juce::Label&, const juce::String& name);

    NoiseReducerProcessor& proc;

    juce::Slider reductionSlider, sensitivitySlider;
    juce::Label reductionLabel, sensitivityLabel, statusLabel;
    juce::ToggleButton listenButton { "Listen to removed noise" };
    juce::TextButton learnButton { "Learn noise" };
    juce::TextButton clearButton { "Clear" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> reductionAttach, sensitivityAttach;
    std::unique_ptr<ButtonAttachment> listenAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoiseReducerEditor)
};
