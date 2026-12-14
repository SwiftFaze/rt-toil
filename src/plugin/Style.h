#pragma once

#include "../dsp/Fx.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace skitter
{

namespace style
{
const juce::Colour panel { 0xffc9cec9 }, panelDark { 0xffb5bbb5 }, line { 0xff9ba29c },
                   ink { 0xff15181a }, inkSoft { 0xff3d4447 }, inkFaint { 0xff2a2f32 };

inline juce::Colour fxColour (Fx fx)
{
    switch (fx)
    {
        case Fx::Stutter:  return juce::Colour (0xffe8412c);
        case Fx::Reverse:  return juce::Colour (0xfff5902b);
        case Fx::Tape:     return juce::Colour (0xffe6c31a);
        case Fx::Shuffle:  return juce::Colour (0xff5bb53f);
        case Fx::Grains:   return juce::Colour (0xff12a594);
        case Fx::Freeze:   return juce::Colour (0xff5cc3ee);
        case Fx::Crush:    return juce::Colour (0xffb97a4b);
        case Fx::BufferFm: return juce::Colour (0xff8257dc);
        case Fx::Resonate: return juce::Colour (0xffde48a8);
        case Fx::Databend: return juce::Colour (0xff2d5bea);
        case Fx::Gate:     return juce::Colour (0xff87918f);
        case Fx::None:
        case Fx::Hold:     break;
    }
    return panelDark;
}

inline juce::Colour textOn (juce::Colour background)
{
    return background.getPerceivedBrightness() > 0.55f ? ink : juce::Colours::white;
}

inline juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Bahnschrift", height, bold ? juce::Font::bold : juce::Font::plain));
}
}

class SkitterLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SkitterLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float position,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return style::font (14.0f); }
    void drawComboBox (juce::Graphics&, int width, int height, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return style::font (14.0f); }
    juce::Font getPopupMenuFont() override { return style::font (15.0f); }
    juce::Font getLabelFont (juce::Label&) override { return style::font (14.0f); }
};

} // namespace skitter
