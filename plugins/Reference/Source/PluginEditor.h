#pragma once

#include "PluginProcessor.h"
#include "CageLookAndFeel.h"
#include "CageSpectrum.h"

class CageReferenceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CageReferenceEditor (CageReferenceProcessor&);
    ~CageReferenceEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setListen (bool reference);

    void drawMeterTable (juce::Graphics&, juce::Rectangle<int>);
    void drawBands (juce::Graphics&, juce::Rectangle<int>);
    void drawSpectrum (juce::Graphics&, juce::Rectangle<int>);
    juce::Path spectrumPath (const cage::SpectrumAnalyser&, float gainDb, juce::Rectangle<float>) const;

    CageReferenceProcessor& proc;
    cage::LookAndFeel lnf;
    cage::SpectrumAnalyser mixSpec, refSpec;

    juce::TextButton mixButton { "MIX" }, refButton { "REF" };
    juce::TextButton matchButton { "LOUDNESS MATCH" }, monoButton { "MONO" }, resetButton { "RESET METERS" };
    juce::Slider trimSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Label trimLabel { {}, "REF TRIM" };

    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<ButtonAttachment> matchAttach, monoAttach;
    std::unique_ptr<SliderAttachment> trimAttach;

    juce::Rectangle<int> headerArea, tableArea, bandArea, spectrumArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CageReferenceEditor)
};
