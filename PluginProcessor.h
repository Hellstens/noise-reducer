#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>
#include <vector>
#include "NoiseReducer.h"

class NoiseReducerProcessor : public juce::AudioProcessor
{
public:
    NoiseReducerProcessor();
    ~NoiseReducerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    using AudioProcessor::processBlock;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TST Noise Reducer"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Called from the editor (message thread)
    void requestLearn (bool shouldLearn) { learnRequest.store (shouldLearn); }
    void requestClear() { clearRequest.store (true); }
    bool isLearning() const { return learningNow.load(); }
    bool hasProfile() const { return profileNow.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::vector<std::unique_ptr<NoiseReducerChannel>> channels;
    std::atomic<float>* reductionParam = nullptr;
    std::atomic<float>* sensitivityParam = nullptr;
    std::atomic<float>* listenParam = nullptr;

    std::atomic<bool> learnRequest { false }, clearRequest { false };
    std::atomic<bool> learningNow { false }, profileNow { false };
    bool wasLearning = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoiseReducerProcessor)
};
