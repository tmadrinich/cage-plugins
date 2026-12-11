#pragma once
// The Cage — shared visual style.

#include <juce_gui_basics/juce_gui_basics.h>

namespace cage
{
namespace colours
{
    const juce::Colour background { 0xff121212 };
    const juce::Colour panel      { 0xff1c1c1c };
    const juce::Colour panelEdge  { 0xff2c2c2c };
    const juce::Colour text       { 0xffe8e6e1 };
    const juce::Colour textDim    { 0xff8a8782 };
    const juce::Colour mix        { 0xffe8a33d }; // amber: your mix
    const juce::Colour ref        { 0xff5aa9e6 }; // steel blue: reference
    const juce::Colour good       { 0xff7cc47f };
    const juce::Colour warn       { 0xffe0574f };
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, colours::background);
        setColour (juce::TextButton::buttonColourId, colours::panel);
        setColour (juce::TextButton::buttonOnColourId, colours::mix);
        setColour (juce::TextButton::textColourOffId, colours::textDim);
        setColour (juce::TextButton::textColourOnId, colours::background);
        setColour (juce::Slider::trackColourId, colours::ref);
        setColour (juce::Slider::backgroundColourId, colours::panelEdge);
        setColour (juce::Slider::thumbColourId, colours::text);
        setColour (juce::Slider::textBoxTextColourId, colours::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, colours::text);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                               bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : bg;
        if (highlighted) c = c.brighter (0.08f);
        if (down)        c = c.darker (0.1f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (colours::panelEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::Font (juce::FontOptions (juce::jmin (16.0f, buttonHeight * 0.45f), juce::Font::bold));
    }
};

inline juce::String formatDb (float value, int decimals = 1)
{
    if (value <= -99.0f)
        return "--";
    return juce::String (value, decimals);
}

} // namespace cage
