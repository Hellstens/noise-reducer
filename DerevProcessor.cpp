#include "DerevProcessor.h"
#include "DerevEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout DerevProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, "Amount",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
                                                       AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "decay", 1 }, "Room decay",
                                                       NormalisableRange<float> (0.2f, 2.5f, 0.01f, 0.6f), 0.8f,
                                                       AudioParameterFloatAttributes().withLabel ("s")));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "listen", 1 }, "Listen to removed room", false));
    return layout;
}

DerevProcessor::DerevProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    amountParam = apvts.getRawParameterValue ("amount");
    decayParam  = apvts.getRawParameterValue ("decay");
    listenParam = apvts.getRawParameterValue ("listen");
}

bool DerevProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void DerevProcessor::prepareToPlay (double sampleRate, int)
{
    core.prepare (sampleRate, juce::jmax (1, getTotalNumInputChannels()));
    setLatencySamples (core.getLatency());
}

void DerevProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (buffer.getNumChannels() < 1) return;

    core.process (buffer.getArrayOfWritePointers(), buffer.getNumSamples(),
                  amountParam->load() / 100.0f, decayParam->load(), listenParam->load() > 0.5f);
}

juce::AudioProcessorEditor* DerevProcessor::createEditor() { return new DerevEditor (*this); }

void DerevProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DerevProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DerevProcessor();
}
