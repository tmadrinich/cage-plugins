#include "PluginEditor.h"

using namespace cage;

namespace
{
struct Band { const char* name; float lo, hi; };
constexpr Band kBands[] = {
    { "SUB",  20.0f,   60.0f   },
    { "LOW",  60.0f,   200.0f  },
    { "MUD",  200.0f,  500.0f  },
    { "MIDS", 500.0f,  2000.0f },
    { "BITE", 2000.0f, 5000.0f },
    { "AIR",  5000.0f, 16000.0f },
};

constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f;
constexpr float kTopDb = -12.0f, kBottomDb = -78.0f;

juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

float freqToX (float f, juce::Rectangle<float> r)
{
    return r.getX() + r.getWidth() * std::log (f / kMinHz) / std::log (kMaxHz / kMinHz);
}

float xToFreq (float x, juce::Rectangle<float> r)
{
    return kMinHz * std::pow (kMaxHz / kMinHz, (x - r.getX()) / r.getWidth());
}

float dbToY (float db, juce::Rectangle<float> r)
{
    return juce::jmap (juce::jlimit (kBottomDb, kTopDb, db), kTopDb, kBottomDb, r.getY(), r.getBottom());
}
} // namespace

//==============================================================================
CageReferenceEditor::CageReferenceEditor (CageReferenceProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    for (auto* b : { &mixButton, &refButton, &matchButton, &monoButton, &resetButton })
        addAndMakeVisible (b);

    mixButton.onClick = [this] { setListen (false); };
    refButton.onClick = [this] { setListen (true); };
    refButton.setColour (juce::TextButton::buttonOnColourId, colours::ref);
    matchButton.setColour (juce::TextButton::buttonOnColourId, colours::good);
    monoButton.setColour (juce::TextButton::buttonOnColourId, colours::warn);

    matchButton.setClickingTogglesState (true);
    monoButton.setClickingTogglesState (true);
    matchAttach = std::make_unique<ButtonAttachment> (proc.params, CageReferenceProcessor::kMatch, matchButton);
    monoAttach  = std::make_unique<ButtonAttachment> (proc.params, CageReferenceProcessor::kMono, monoButton);

    resetButton.onClick = [this]
    {
        proc.resetRequested.store (true);
        mixSpec.reset();
        refSpec.reset();
    };

    trimSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
    trimSlider.setTextValueSuffix (" dB");
    trimSlider.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (trimSlider);
    trimAttach = std::make_unique<SliderAttachment> (proc.params, CageReferenceProcessor::kTrim, trimSlider);

    trimLabel.setFont (font (11.0f, true));
    trimLabel.setColour (juce::Label::textColourId, colours::textDim);
    addAndMakeVisible (trimLabel);

    setSize (980, 640);
    startTimerHz (30);
}

CageReferenceEditor::~CageReferenceEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void CageReferenceEditor::setListen (bool reference)
{
    if (auto* param = proc.params.getParameter (CageReferenceProcessor::kListen))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (reference ? 1.0f : 0.0f);
        param->endChangeGesture();
    }
}

void CageReferenceEditor::timerCallback()
{
    mixSpec.update (proc.mix.tap);
    refSpec.update (proc.ref.tap);

    const bool listeningRef = proc.params.getRawParameterValue (CageReferenceProcessor::kListen)->load() > 0.5f;
    mixButton.setToggleState (! listeningRef, juce::dontSendNotification);
    refButton.setToggleState (listeningRef, juce::dontSendNotification);
    repaint();
}

//==============================================================================
void CageReferenceEditor::resized()
{
    auto r = getLocalBounds().reduced (16);

    headerArea = r.removeFromTop (48);
    r.removeFromTop (8);

    auto controls = r.removeFromTop (48);
    mixButton.setBounds (controls.removeFromLeft (110));
    controls.removeFromLeft (4);
    refButton.setBounds (controls.removeFromLeft (110));
    controls.removeFromLeft (20);
    matchButton.setBounds (controls.removeFromLeft (160).reduced (0, 6));
    controls.removeFromLeft (8);
    monoButton.setBounds (controls.removeFromLeft (90).reduced (0, 6));
    controls.removeFromLeft (8);
    resetButton.setBounds (controls.removeFromLeft (140).reduced (0, 6));
    controls.removeFromLeft (16);
    trimLabel.setBounds (controls.removeFromLeft (70));
    trimSlider.setBounds (controls.reduced (0, 10));

    r.removeFromTop (12);
    auto middle = r.removeFromTop (210);
    tableArea = middle.removeFromLeft (middle.getWidth() / 2 + 20);
    middle.removeFromLeft (12);
    bandArea = middle;

    r.removeFromTop (12);
    spectrumArea = r;
}

void CageReferenceEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    const bool listeningRef = refButton.getToggleState();
    const bool refLive = proc.referencePresent.load();

    // ---- Header ----
    auto h = headerArea;
    g.setColour (colours::text);
    g.setFont (font (24.0f, true));
    g.drawText ("CAGE REFERENCE", h.removeFromTop (28), juce::Justification::left);
    g.setColour (colours::textDim);
    g.setFont (font (11.0f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("THE CAGE  \xc2\xb7  BULLPEN RECORDS")), h, juce::Justification::left);

    {
        auto status = headerArea.withTrimmedLeft (headerArea.getWidth() - 460);
        g.setFont (font (13.0f, true));
        if (listeningRef)
        {
            g.setColour (colours::ref);
            g.drawText ("LISTENING: REFERENCE  -  SWITCH TO MIX BEFORE YOU BOUNCE", status, juce::Justification::right);
        }
        else if (! refLive)
        {
            g.setColour (colours::warn);
            g.drawText ("NO REFERENCE SIGNAL  -  SET SIDE CHAIN IN PLUGIN HEADER", status, juce::Justification::right);
        }
        else
        {
            g.setColour (colours::good);
            g.drawText ("REFERENCE LIVE", status, juce::Justification::right);
        }
    }

    drawMeterTable (g, tableArea);
    drawBands (g, bandArea);
    drawSpectrum (g, spectrumArea);

    if (listeningRef)
    {
        g.setColour (colours::ref);
        g.drawRect (getLocalBounds(), 3);
    }
}

//==============================================================================
void CageReferenceEditor::drawMeterTable (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (area.toFloat(), 8.0f);
    auto r = area.reduced (14, 10);

    const auto& m = proc.mix;
    const auto& f = proc.ref;
    const bool refLive = proc.referencePresent.load();

    const float mI = m.loudness.getIntegrated(), rI = f.loudness.getIntegrated();
    const float mTp = m.truePeak.getMaxDb(), rTp = f.truePeak.getMaxDb();
    const float mPlr = (mI > -70.0f && mTp > -99.0f) ? mTp - mI : kSilenceDb;
    const float rPlr = (rI > -70.0f && rTp > -99.0f) ? rTp - rI : kSilenceDb;

    struct Row { const char* label; float mixV, refV; const char* unit; bool showDelta; };
    const Row rows[] = {
        { "INTEGRATED",   mI, rI, "LUFS", true },
        { "SHORT-TERM",   m.loudness.getShortTerm(), f.loudness.getShortTerm(), "LUFS", true },
        { "MOMENTARY",    m.loudness.getMomentary(), f.loudness.getMomentary(), "LUFS", false },
        { "TRUE PEAK MAX", mTp, rTp, "dBTP", true },
        { "PLR (PUNCH)",  mPlr, rPlr, "dB", true },
    };

    const int labelW = 130, colW = (r.getWidth() - labelW) / 3;
    auto header = r.removeFromTop (22);
    g.setFont (font (11.0f, true));
    header.removeFromLeft (labelW);
    g.setColour (colours::mix);
    g.drawText ("MIX", header.removeFromLeft (colW), juce::Justification::centred);
    g.setColour (colours::ref);
    g.drawText ("REF", header.removeFromLeft (colW), juce::Justification::centred);
    g.setColour (colours::textDim);
    g.drawText ("MIX - REF", header, juce::Justification::centred);

    const int rowH = (r.getHeight() - 26) / (int) std::size (rows);
    for (const auto& row : rows)
    {
        auto line = r.removeFromTop (rowH);
        g.setColour (colours::textDim);
        g.setFont (font (11.0f, true));
        g.drawText (row.label, line.removeFromLeft (labelW), juce::Justification::centredLeft);

        g.setFont (font (20.0f, true));
        g.setColour (colours::mix);
        g.drawText (formatDb (row.mixV), line.removeFromLeft (colW), juce::Justification::centred);
        g.setColour (colours::ref);
        g.drawText (refLive ? formatDb (row.refV) : "--", line.removeFromLeft (colW), juce::Justification::centred);

        if (row.showDelta && refLive && row.mixV > -99.0f && row.refV > -99.0f)
        {
            const float d = row.mixV - row.refV;
            g.setColour (std::abs (d) < 1.0f ? colours::good : colours::text);
            g.setFont (font (16.0f, true));
            g.drawText ((d >= 0 ? "+" : "") + juce::String (d, 1), line, juce::Justification::centred);
        }
    }

    // Correlation row
    auto line = r;
    g.setColour (colours::textDim);
    g.setFont (font (11.0f, true));
    g.drawText ("CORRELATION", line.removeFromLeft (labelW), juce::Justification::centredLeft);
    g.setFont (font (15.0f, true));
    const float mc = m.correlation.get(), rc = f.correlation.get();
    g.setColour (mc < 0.0f ? colours::warn : colours::mix);
    g.drawText (juce::String (mc, 2), line.removeFromLeft (colW), juce::Justification::centred);
    g.setColour (rc < 0.0f ? colours::warn : colours::ref);
    g.drawText (refLive ? juce::String (rc, 2) : "--", line.removeFromLeft (colW), juce::Justification::centred);
}

//==============================================================================
void CageReferenceEditor::drawBands (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (area.toFloat(), 8.0f);
    auto r = area.reduced (14, 10);

    g.setColour (colours::textDim);
    g.setFont (font (11.0f, true));
    g.drawText ("TONAL BALANCE  -  MIX vs REF (LOUDNESS MATCHED)", r.removeFromTop (22), juce::Justification::centredLeft);

    const bool refLive = proc.referencePresent.load();
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const float gainDb = proc.appliedRefGainDb.load();
    constexpr float range = 6.0f;

    const int rowH = r.getHeight() / (int) std::size (kBands);
    for (const auto& band : kBands)
    {
        auto line = r.removeFromTop (rowH).reduced (0, 3);
        g.setColour (colours::textDim);
        g.setFont (font (11.0f, true));
        g.drawText (band.name, line.removeFromLeft (44), juce::Justification::centredLeft);

        auto valueArea = line.removeFromRight (90);
        auto bar = line.toFloat().reduced (4, 4);
        g.setColour (colours::panelEdge);
        g.fillRoundedRectangle (bar, 3.0f);
        const float cx = bar.getCentreX();
        g.setColour (colours::textDim.withAlpha (0.5f));
        g.drawVerticalLine ((int) cx, bar.getY() - 2, bar.getBottom() + 2);

        if (! refLive)
            continue;

        const float d = mixSpec.bandDb (band.lo, band.hi, sr) - (refSpec.bandDb (band.lo, band.hi, sr) + gainDb);
        const float w = juce::jlimit (-1.0f, 1.0f, d / range) * bar.getWidth() * 0.5f;
        const auto c = std::abs (d) < 1.5f ? colours::good : (d > 0 ? colours::mix : colours::ref);
        g.setColour (c);
        g.fillRoundedRectangle (w >= 0 ? juce::Rectangle<float> (cx, bar.getY(), w, bar.getHeight())
                                       : juce::Rectangle<float> (cx + w, bar.getY(), -w, bar.getHeight()), 3.0f);

        g.setFont (font (13.0f, true));
        const juce::String word = std::abs (d) < 1.5f ? "close" : (d > 0 ? "heavy" : "light");
        g.drawText ((d >= 0 ? "+" : "") + juce::String (d, 1) + " " + word, valueArea, juce::Justification::centredRight);
    }
}

//==============================================================================
juce::Path CageReferenceEditor::spectrumPath (const SpectrumAnalyser& spec, float gainDb,
                                              juce::Rectangle<float> r) const
{
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const double binHz = sr / (double) SpectrumAnalyser::size;
    const float gain = juce::Decibels::decibelsToGain (gainDb);
    const float gainPow = gain * gain;

    juce::Path p;
    bool started = false;
    for (float x = r.getX(); x <= r.getRight(); x += 2.0f)
    {
        // 1/3-octave smoothing; interpolate between bins where the window is narrower than a bin
        const float f = xToFreq (x, r);
        const float flo = f * 0.891f / (float) binHz, fhi = f * 1.122f / (float) binHz;
        float pow;
        if (fhi - flo < 2.0f)
        {
            const float pos = juce::jlimit (1.0f, (float) SpectrumAnalyser::numBins - 2.0f, f / (float) binHz);
            const int b = (int) pos;
            const float t = pos - (float) b;
            pow = (spec.fastPower (b) * (1.0f - t) + spec.fastPower (b + 1) * t) * gainPow;
        }
        else
        {
            const int lo = juce::jlimit (1, SpectrumAnalyser::numBins - 1, (int) flo);
            const int hi = juce::jlimit (lo + 1, SpectrumAnalyser::numBins, (int) std::ceil (fhi));
            float sum = 0.0f;
            for (int b = lo; b < hi; ++b)
                sum += spec.fastPower (b);
            pow = sum / (float) (hi - lo) * gainPow;
        }

        // +3 dB/octave tilt around 1 kHz so a balanced mix reads roughly flat
        const float db = 10.0f * std::log10 (pow + 1.0e-12f) + 3.0f * std::log2 (f / 1000.0f);
        const float y = dbToY (db, r);
        if (! started) { p.startNewSubPath (x, y); started = true; }
        else           p.lineTo (x, y);
    }
    return p;
}

void CageReferenceEditor::drawSpectrum (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (area.toFloat(), 8.0f);
    auto r = area.reduced (14, 12).toFloat();
    r.removeFromBottom (16);

    // Problem zones
    auto zone = [&] (float lo, float hi, const char* name)
    {
        const float x0 = freqToX (lo, r), x1 = freqToX (hi, r);
        g.setColour (colours::text.withAlpha (0.035f));
        g.fillRect (juce::Rectangle<float> (x0, r.getY(), x1 - x0, r.getHeight()));
        g.setColour (colours::textDim.withAlpha (0.6f));
        g.setFont (font (10.0f, true));
        g.drawText (name, juce::Rectangle<float> (x0, r.getY() + 2, x1 - x0, 14), juce::Justification::centred);
    };
    zone (200.0f, 500.0f, "MUD");
    zone (2000.0f, 5000.0f, "HARSH");

    // Grid
    g.setFont (font (10.0f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = freqToX (f, r);
        g.setColour (colours::panelEdge);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (colours::textDim);
        const juce::String label = f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f);
        g.drawText (label, juce::Rectangle<float> (x - 20, r.getBottom() + 2, 40, 14), juce::Justification::centred);
    }
    for (float db = kTopDb - 12.0f; db > kBottomDb; db -= 12.0f)
    {
        g.setColour (colours::panelEdge);
        g.drawHorizontalLine ((int) dbToY (db, r), r.getX(), r.getRight());
    }

    // Curves: reference drawn at the level you hear it (match + trim applied).
    if (proc.referencePresent.load())
    {
        auto refPath = spectrumPath (refSpec, proc.appliedRefGainDb.load(), r);
        g.setColour (colours::ref.withAlpha (0.9f));
        g.strokePath (refPath, juce::PathStrokeType (2.0f));
    }
    auto mixPath = spectrumPath (mixSpec, 0.0f, r);
    {
        juce::Path fill (mixPath);
        fill.lineTo (r.getRight(), r.getBottom());
        fill.lineTo (r.getX(), r.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colours::mix.withAlpha (0.18f), 0, r.getY(),
                                                 colours::mix.withAlpha (0.0f), 0, r.getBottom(), false));
        g.fillPath (fill);
    }
    g.setColour (colours::mix);
    g.strokePath (mixPath, juce::PathStrokeType (2.0f));

    // Legend
    g.setFont (font (11.0f, true));
    auto legend = juce::Rectangle<float> (r.getRight() - 200, r.getY() + 4, 196, 16);
    g.setColour (colours::mix);
    g.drawText ("MIX", legend.removeFromLeft (60), juce::Justification::centredRight);
    g.setColour (colours::ref);
    g.drawText ("REF (MATCHED)", legend, juce::Justification::centredRight);
}
