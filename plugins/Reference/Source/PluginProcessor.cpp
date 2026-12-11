#include "PluginProcessor.h"
#include "PluginEditor.h"

CageReferenceProcessor::CageReferenceProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",      juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",     juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Side Chain", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "CageReference", createLayout())
{
    listenParam = params.getRawParameterValue (kListen);
    matchParam  = params.getRawParameterValue (kMatch);
    monoParam   = params.getRawParameterValue (kMono);
    trimParam   = params.getRawParameterValue (kTrim);
}

juce::AudioProcessorValueTreeState::ParameterLayout CageReferenceProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { kListen, 1 }, "Listen Reference", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { kMatch, 1 },  "Loudness Match", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { kMono, 1 },   "Mono", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { kTrim, 1 }, "Reference Trim",
                                                       NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    return layout;
}

bool CageReferenceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn  = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::stereo() || mainIn != mainOut)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! (sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo()))
            return false;
    }
    return true;
}

void CageReferenceProcessor::prepareToPlay (double sampleRate, int)
{
    for (auto* c : { &mix, &ref })
    {
        c->loudness.prepare (sampleRate);
        c->truePeak.reset();
        c->correlation.prepare (sampleRate);
    }
    abFade.reset (sampleRate, 0.015);   // 15 ms crossfade between mix and ref
    refGain.reset (sampleRate, 0.25);   // smooth match-gain changes
    abFade.setCurrentAndTargetValue (listenParam->load() > 0.5f ? 1.0f : 0.0f);
    refGain.setCurrentAndTargetValue (1.0f);
    silentRefBlocks = 0;
}

void CageReferenceProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0)
        return;

    if (resetRequested.exchange (false))
    {
        for (auto* c : { &mix, &ref })
        {
            c->loudness.reset();
            c->truePeak.reset();
        }
    }

    // ---- Mix (main input) ------------------------------------------------
    auto main = getBusBuffer (buffer, true, 0);
    float* mL = main.getWritePointer (0);
    float* mR = main.getNumChannels() > 1 ? main.getWritePointer (1) : nullptr;

    mix.loudness.process (mL, mR, numSamples);
    mix.truePeak.process (mL, mR, numSamples);
    mix.correlation.process (mL, mR, numSamples);
    mix.tap.push (mL, mR, numSamples);

    // ---- Reference (side chain) -----------------------------------------
    const float* rL = nullptr;
    const float* rR = nullptr;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0)
        {
            rL = sc.getReadPointer (0);
            rR = sc.getNumChannels() > 1 ? sc.getReadPointer (1) : nullptr;
        }
    }

    if (rL != nullptr)
    {
        ref.loudness.process (rL, rR, numSamples);
        ref.truePeak.process (rL, rR, numSamples);
        ref.correlation.process (rL, rR, numSamples);
        ref.tap.push (rL, rR, numSamples);

        const bool silent = juce::FloatVectorOperations::findMinAndMax (rL, numSamples).getLength() < 1.0e-5f;
        silentRefBlocks = silent ? silentRefBlocks + 1 : 0;
    }
    referencePresent.store (rL != nullptr && silentRefBlocks < 200);

    // ---- Loudness match: move the reference to the mix, never the mix ----
    float targetDb = 0.0f;
    if (rL != nullptr && matchParam->load() > 0.5f)
    {
        float m = mix.loudness.getIntegrated(), r = ref.loudness.getIntegrated();
        if (m <= -70.0f || r <= -70.0f)
        {
            m = mix.loudness.getShortTerm();
            r = ref.loudness.getShortTerm();
        }
        if (m > -70.0f && r > -70.0f)
            targetDb = juce::jlimit (-30.0f, 12.0f, m - r);
        else
            targetDb = appliedRefGainDb.load() - trimParam->load(); // hold last value during silence
    }
    targetDb += trimParam->load();
    appliedRefGainDb.store (targetDb);
    refGain.setTargetValue (juce::Decibels::decibelsToGain (targetDb));

    // ---- Output -----------------------------------------------------------
    const bool wantRef = listenParam->load() > 0.5f && rL != nullptr;
    abFade.setTargetValue (wantRef ? 1.0f : 0.0f);

    if (rL != nullptr && (abFade.isSmoothing() || abFade.getCurrentValue() > 0.0f))
    {
        const float* refR = rR != nullptr ? rR : rL;
        for (int i = 0; i < numSamples; ++i)
        {
            const float a = abFade.getNextValue();
            const float g = refGain.getNextValue() * a;
            mL[i] = mL[i] * (1.0f - a) + rL[i] * g;
            if (mR != nullptr)
                mR[i] = mR[i] * (1.0f - a) + refR[i] * g;
        }
    }
    else
    {
        abFade.skip (numSamples);
        refGain.skip (numSamples);
    }

    if (mR != nullptr && monoParam->load() > 0.5f)
    {
        for (int i = 0; i < numSamples; ++i)
            mL[i] = mR[i] = 0.5f * (mL[i] + mR[i]);
    }
}

void CageReferenceProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = params.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void CageReferenceProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (params.state.getType()))
            params.replaceState (juce::ValueTree::fromXml (*xml));

    // Always reopen on MIX so a saved session can never bounce the reference.
    if (auto* p = params.getParameter (kListen))
        p->setValueNotifyingHost (0.0f);
}

juce::AudioProcessorEditor* CageReferenceProcessor::createEditor()
{
    return new CageReferenceEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CageReferenceProcessor();
}
