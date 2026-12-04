#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout NoiseReducerProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "reduction", 1 }, "Reduction",
                                                       NormalisableRange<float> (0.0f, 40.0f, 0.1f), 15.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "sensitivity", 1 }, "Sensitivity",
                                                       NormalisableRange<float> (0.3f, 4.0f, 0.01f, 0.6f), 1.5f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "listen", 1 }, "Listen to removed noise", false));
    return layout;
}

NoiseReducerProcessor::NoiseReducerProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    reductionParam   = apvts.getRawParameterValue ("reduction");
    sensitivityParam = apvts.getRawParameterValue ("sensitivity");
    listenParam      = apvts.getRawParameterValue ("listen");
}

bool NoiseReducerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void NoiseReducerProcessor::prepareToPlay (double, int)
{
    const int n = juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels());
    channels.clear();
    for (int i = 0; i < n; ++i)
        channels.push_back (std::make_unique<NoiseReducerChannel>());
    setLatencySamples (NoiseReducerChannel::latency);
    wasLearning = false;
    learningNow = false;
    profileNow = false;
}

void NoiseReducerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (clearRequest.exchange (false))
        for (auto& c : channels) c->clearProfile();

    const bool wantLearn = learnRequest.load();
    if (wantLearn && ! wasLearning)
        for (auto& c : channels) c->startLearning();
    if (! wantLearn && wasLearning)
        for (auto& c : channels) c->stopLearning();
    wasLearning = wantLearn;

    const float reduction   = reductionParam->load();
    const float sensitivity = sensitivityParam->load();
    const bool  listen      = listenParam->load() > 0.5f;

    const int numCh = juce::jmin (buffer.getNumChannels(), (int) channels.size());
    for (int ch = 0; ch < numCh; ++ch)
        channels[(size_t) ch]->process (buffer.getWritePointer (ch), buffer.getNumSamples(),
                                        reduction, sensitivity, listen);

    learningNow = wantLearn;
    profileNow = ! channels.empty() && channels[0]->hasLearnedProfile();
}

juce::AudioProcessorEditor* NoiseReducerProcessor::createEditor()
{
    return new NoiseReducerEditor (*this);
}

void NoiseReducerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void NoiseReducerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NoiseReducerProcessor();
}
