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

// An on/off square: filled while on, hollow while off. Its colour is what it switches.
class PowerSquare : public juce::Button
{
public:
    PowerSquare();
    void show (bool on, juce::Colour colour); // a transparent colour means the text colour

private:
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool on = true;
    juce::Colour colour;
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
    int getSelected() const { return selected; }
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

class MoverChip;

// What an LFO or envelope tile hands over while it is dragged onto a knob.
juce::String sourceDragDescription (int source);
int sourceFromDragDescription (const juce::var&); // -1 when it isn't one

// A knob with its name below, which turns into the value while it's used. Shows the span
// its mover covers, and a red tick where it is right now. With a chip, an LFO or envelope
// can be dropped on it, and right-clicking it opens the modulation menu.
class Dial : public juce::Slider,
             public juce::DragAndDropTarget
{
public:
    explicit Dial (const juce::String& label);

    MoverChip* chip = nullptr; // what moves it, if anything can
    int ownSource = -1;        // a source's own setting can't be moved by that source
    void setLit (bool);        // ringed while the tile of what moves it is under the mouse
    bool isDropOver() const { return dropOver; } // an LFO or envelope in the hand is over it

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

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
    bool dropWanted() const; // an LFO or envelope this dial would take is being dragged

    juce::String label;
    KnobSpan span { 0.0f, 0.0f };
    float liveValue = 0.0f;
    bool moving = false, lit = false, dropOver = false;
};

// What moves a knob, and how far: the source's name over a bar for the depth. Drag up or
// down for the depth, click for the menu. Shows nothing, and takes no clicks, while
// nothing moves the knob: an LFO is dropped on the knob, or picked from its right-click.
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
    void assign (Mover);  // a source dropped on the knob
    void showMenu();      // which source moves it, new ones, or none
    bool hitTest (int, int) override { return mover != Mover::None; }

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
