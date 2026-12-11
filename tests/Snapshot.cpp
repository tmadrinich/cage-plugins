// Renders the Cage Reference UI to a PNG with synthetic mix + reference audio.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../plugins/Reference/Source/PluginProcessor.h"
#include "../plugins/Reference/Source/PluginEditor.h"

struct Pink
{
    juce::Random rng { 1234 };
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    float next()
    {
        const float w = rng.nextFloat() * 2.0f - 1.0f;
        b0 = 0.99886f * b0 + w * 0.0555179f; b1 = 0.99332f * b1 + w * 0.0750759f;
        b2 = 0.96900f * b2 + w * 0.1538520f; b3 = 0.86650f * b3 + w * 0.3104856f;
        b4 = 0.55000f * b4 + w * 0.5329522f; b5 = -0.7616f * b5 - w * 0.0168980f;
        const float out = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
        b6 = w * 0.115926f;
        return out * 0.11f;
    }
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000.0;
    const int block = 1600;

    CageReferenceProcessor proc;
    proc.setRateAndBufferSizeDetails (sr, block);
    proc.prepareToPlay (sr, block);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);

    // Mix: pink noise with a +4 dB bump at 300 Hz (mud) and darker top. Ref: louder, brighter.
    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    juce::dsp::IIR::Filter<float> mud[2], dark[2], air[2], sub[2];
    for (int c = 0; c < 2; ++c)
    {
        mud[c].coefficients  = Coeffs::makePeakFilter (sr, 300.0f, 0.8f, juce::Decibels::decibelsToGain (4.0f));
        dark[c].coefficients = Coeffs::makeHighShelf (sr, 6000.0f, 0.7f, juce::Decibels::decibelsToGain (-3.0f));
        air[c].coefficients  = Coeffs::makeHighShelf (sr, 8000.0f, 0.7f, juce::Decibels::decibelsToGain (2.0f));
        sub[c].coefficients  = Coeffs::makeLowShelf (sr, 70.0f, 0.7f, juce::Decibels::decibelsToGain (2.0f));
    }
    Pink pm[2], pr[2];
    for (int c = 0; c < 2; ++c) { pm[c].rng.setSeed (11 + c); pr[c].rng.setSeed (77 + c); }

    juce::AudioBuffer<float> buf (4, block);
    juce::MidiBuffer midi;
    const float mixGain = 0.55f, refGain = 1.25f;
    for (int iter = 0; iter < 300; ++iter) // 10 s
    {
        for (int i = 0; i < block; ++i)
        {
            const float cm = pm[0].next(), cr = pr[0].next();
            for (int c = 0; c < 2; ++c)
            {
                const float nm = 0.85f * cm + 0.35f * pm[1].next(), nr = 0.8f * cr + 0.4f * pr[1].next();
                (void) nm; (void) nr;
                buf.setSample (c, i, mixGain * dark[c].processSample (mud[c].processSample (nm)));
                buf.setSample (2 + c, i, juce::jlimit (-1.0f, 1.0f, refGain * air[c].processSample (sub[c].processSample (nr))));
            }
        }
        proc.processBlock (buf, midi);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (34);
    }

    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (argc > 1 ? argv[1] : "snapshot.png");
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
    return 0;
}
