#include "PluginProcessor.h"

juce::AudioProcessorValueTreeState::ParameterLayout BassDriveProcessor::createLayout()
{
    using Attr = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 }, "Mode", juce::StringArray { "Bass", "Drums" }, 0));

    auto addPercent = [&layout] (const char* id, const char* name, float def)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
            Attr().withLabel ("%")));
    };

    addPercent ("drive",   "Drive",    40.0f);
    addPercent ("tone",    "Tone",     70.0f);
    addPercent ("lowkeep", "Low Keep", 50.0f);
    addPercent ("punch",   "Punch",    30.0f);
    addPercent ("mix",     "Mix",     100.0f);

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "output", 1 }, "Output",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        Attr().withLabel ("dB")));

    return layout;
}

BassDriveProcessor::BassDriveProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pMode    = apvts.getRawParameterValue ("mode");
    pDrive   = apvts.getRawParameterValue ("drive");
    pTone    = apvts.getRawParameterValue ("tone");
    pLowKeep = apvts.getRawParameterValue ("lowkeep");
    pPunch   = apvts.getRawParameterValue ("punch");
    pMix     = apvts.getRawParameterValue ("mix");
    pOutput  = apvts.getRawParameterValue ("output");
}

bool BassDriveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void BassDriveProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    xover.prepare (spec);
    xover.reset();
    lastCross = -1.0f;

    auto coef = [sampleRate] (double ms)
    {
        return (float) (1.0 - std::exp (-1.0 / (0.001 * ms * sampleRate)));
    };
    aFast = coef (0.5);
    rFast = coef (20.0);
    aSlow = coef (20.0);
    rSlow = coef (150.0);

    sDrive.reset (sampleRate, 0.03);   sDrive.setCurrentAndTargetValue (*pDrive * 0.01f);
    sTone.reset (sampleRate, 0.03);    sTone.setCurrentAndTargetValue (*pTone * 0.01f);
    sLowKeep.reset (sampleRate, 0.03); sLowKeep.setCurrentAndTargetValue (*pLowKeep * 0.01f);
    sPunch.reset (sampleRate, 0.03);   sPunch.setCurrentAndTargetValue (*pPunch * 0.01f);
    sMix.reset (sampleRate, 0.03);     sMix.setCurrentAndTargetValue (*pMix * 0.01f);
    sOutput.reset (sampleRate, 0.03);  sOutput.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));

    for (int c = 0; c < 2; ++c)
        toneState[c] = dcX[c] = dcY[c] = 0.0f;
    envFast = envSlow = 0.0f;
}

void BassDriveProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, numSamples);

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    if (numCh == 0)
        return;

    const bool drums = pMode->load() > 0.5f;
    const float cross = drums ? 90.0f : 65.0f;
    if (cross != lastCross)
    {
        xover.setCutoffFrequency (cross);
        lastCross = cross;
    }

    const float driveMaxDb = drums ? 20.0f : 28.0f;
    const float bias = drums ? 0.05f : 0.18f;
    const float punchScale = drums ? 1.0f : 0.5f;
    const float biasOffset = std::tanh (bias);

    sDrive.setTargetValue (pDrive->load() * 0.01f);
    sTone.setTargetValue (pTone->load() * 0.01f);
    sLowKeep.setTargetValue (pLowKeep->load() * 0.01f);
    sPunch.setTargetValue (pPunch->load() * 0.01f);
    sMix.setTargetValue (pMix->load() * 0.01f);
    sOutput.setTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));

    float* data[2] { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    const float maxTone = 0.45f * (float) sr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float drive   = sDrive.getNextValue();
        const float tone    = sTone.getNextValue();
        const float lowKeep = sLowKeep.getNextValue();
        const float punch   = sPunch.getNextValue();
        const float mix     = sMix.getNextValue();
        const float outGain = sOutput.getNextValue();

        const float g = juce::Decibels::decibelsToGain (drive * driveMaxDb);
        const float makeup = 1.0f / std::sqrt (g);

        const float fc = juce::jmin (1500.0f * std::pow (13.0f, tone), maxTone);
        const float a = std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);

        float outS[2] { 0.0f, 0.0f };

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float dry = data[ch][i];

            float lo = 0.0f, hi = 0.0f;
            xover.processSample (ch, dry, lo, hi);

            const float toSat = hi + (1.0f - lowKeep) * lo;
            float s = (std::tanh (toSat * g + bias) - biasOffset) * makeup;

            // remove DC offset made by the asymmetric shaping
            const float y = s - dcX[ch] + 0.995f * dcY[ch];
            dcX[ch] = s;
            dcY[ch] = y;

            float wet = y + lowKeep * lo;

            // Tone: one-pole low-pass on the wet signal
            toneState[ch] = (1.0f - a) * wet + a * toneState[ch];
            wet = toneState[ch];

            outS[ch] = dry * (1.0f - mix) + wet * mix;
        }

        // Punch: boost the start of each hit (stereo-linked)
        const float det = juce::jmax (std::abs (outS[0]), std::abs (outS[numCh > 1 ? 1 : 0]));
        envFast += (det > envFast ? aFast : rFast) * (det - envFast);
        envSlow += (det > envSlow ? aSlow : rSlow) * (det - envSlow);

        const float diffDb = 20.0f * std::log10 ((envFast + 1.0e-4f) / (envSlow + 1.0e-4f));
        const float boostDb = juce::jlimit (0.0f, 15.0f, diffDb) * punch * punchScale * 0.7f;
        const float pg = juce::Decibels::decibelsToGain (boostDb) * outGain;

        for (int ch = 0; ch < numCh; ++ch)
            data[ch][i] = outS[ch] * pg;
    }
}

juce::AudioProcessorEditor* BassDriveProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

void BassDriveProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BassDriveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BassDriveProcessor();
}
