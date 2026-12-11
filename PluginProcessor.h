#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

class BassDriveProcessor : public juce::AudioProcessor
{
public:
    BassDriveProcessor();
    ~BassDriveProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TST Bass Drive"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pDrive = nullptr;
    std::atomic<float>* pTone = nullptr;
    std::atomic<float>* pLowKeep = nullptr;
    std::atomic<float>* pPunch = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOutput = nullptr;

    juce::SmoothedValue<float> sDrive, sTone, sLowKeep, sPunch, sMix, sOutput;

    juce::dsp::LinkwitzRileyFilter<float> xover;
    float lastCross = -1.0f;

    float toneState[2] { 0.0f, 0.0f };
    float dcX[2] { 0.0f, 0.0f };
    float dcY[2] { 0.0f, 0.0f };
    float envFast = 0.0f;
    float envSlow = 0.0f;

    double sr = 44100.0;
    float aFast = 0.0f, rFast = 0.0f, aSlow = 0.0f, rSlow = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassDriveProcessor)
};
