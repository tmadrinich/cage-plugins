#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CageMeters.h"

// Cage Reference
// Main input  = your mix (put it last on the Stereo Out).
// Side chain  = the reference (Spotify via BlackHole, or any track/bus).
// The MIX path is never changed except by MONO. Only the reference is gain-matched.
class CageReferenceProcessor : public juce::AudioProcessor
{
public:
    CageReferenceProcessor();
    ~CageReferenceProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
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

    // ---- Shared with the editor ------------------------------------------
    struct Channel
    {
        cage::LoudnessMeter loudness;
        cage::TruePeakMeter truePeak;
        cage::CorrelationMeter correlation;
        cage::SampleTap tap;
    };

    Channel mix, ref;
    juce::AudioProcessorValueTreeState params;

    std::atomic<bool>  resetRequested { false };
    std::atomic<bool>  referencePresent { false }; // side chain connected and carrying audio
    std::atomic<float> appliedRefGainDb { 0.0f };  // gain currently applied to the reference

    static constexpr const char* kListen = "listen";
    static constexpr const char* kMatch  = "match";
    static constexpr const char* kMono   = "mono";
    static constexpr const char* kTrim   = "refTrim";

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float>* listenParam = nullptr;
    std::atomic<float>* matchParam  = nullptr;
    std::atomic<float>* monoParam   = nullptr;
    std::atomic<float>* trimParam   = nullptr;

    juce::LinearSmoothedValue<float> abFade { 0.0f };  // 0 = mix, 1 = ref
    juce::LinearSmoothedValue<float> refGain { 1.0f };
    int silentRefBlocks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CageReferenceProcessor)
};
