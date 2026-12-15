#pragma once

#include "Parameters.h"
#include "Style.h"

namespace toil
{

// An outlined button. Fills on hover, and while switched on.
class OutlineButton : public juce::Button
{
public:
    explicit OutlineButton (const juce::String& text, const juce::String& tip = {});
    bool live = false; // fills with red while switched on

private:
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

class IconButton : public juce::Button
{
public:
    IconButton (Icon, const juce::String& name);
    void setIcon (Icon);

private:
    void paintButton (juce::Graphics&, bool over, bool down) override;
    Icon icon;
};

// One choice out of a few, shown side by side.
class Segments : public juce::Component,
                 public juce::SettableTooltipClient
{
public:
    Segments (juce::StringArray names, const juce::String& title);
    void setSelected (int);
    std::function<void (int)> onPick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    int indexAt (juce::Point<int>) const;
    juce::StringArray names;
    int selected = 0, hovered = -1;
};

// A knob with its name below, which turns into the value while it's used. Shows the span
// its mover covers, and a red tick where it is right now.
class Dial : public juce::Slider
{
public:
    explicit Dial (const juce::String& label);

    void setMotion (KnobSpan, float now, bool moving);
    std::function<void()> onTouch; // just before any change by hand
    std::function<juce::String()> valueText;
    bool bipolar = false;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    juce::String label;
    KnobSpan span { 0.0f, 0.0f };
    float liveValue = 0.0f;
    bool moving = false;
};

// Picks what moves a knob, and how far. Click to pick, drag up or down for the amount.
class MoverChip : public juce::Component,
                  public juce::SettableTooltipClient
{
public:
    MoverChip();
    void set (Mover, float amount);
    void setNames (const juce::StringArray&); // "None", then each source
    std::function<void (Mover, float)> onChange;
    // Adds an LFO or envelope and returns what moves the knob now, or Mover::None when
    // there is no room. Offered in the menu when set.
    std::function<Mover (SourceKind)> onCreate;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    juce::StringArray names { "None" };
    Mover mover = Mover::None;
    float amount = 0.0f, amountAtStart = 0.0f;
    bool dragged = false;
};

} // namespace toil
