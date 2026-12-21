#pragma once

#include "Controls.h"
#include "Processor.h"

namespace toil
{

// The MODULATION strip: a tile for each LFO and envelope, the + that adds one, and the
// settings of the one picked, at the right.

// One LFO or envelope in the strip: its power square and name, its shape moving in time,
// and the handle that is dragged onto a knob to have it moved. Click it to edit it.
class SourceTile : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    static constexpr int width = 72;

    SourceTile (Processor&, int index, SourceKind);
    void refresh (const Patch&, const Movers::Sources&, bool picked);
    bool isHovered() const { return isMouseOver (true) || grip.dragging; }

    std::function<void (int)> onPick;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    // Dragged onto a knob, it has this source move it.
    struct Grip : juce::Component, juce::SettableTooltipClient
    {
        explicit Grip (SourceTile&);
        void paint (juce::Graphics&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        SourceTile& tile;
        bool dragging = false;
    };

    bool isEnvelope() const { return kind == SourceKind::Envelope; }

    Processor& processor;
    const int index;
    const SourceKind kind;
    Patch patch;
    juce::String name;
    float live = 0.0f;
    double cycles = 0.0;
    bool picked = false;
    PowerSquare power;
    Grip grip;
};

// The settings of the LFO or envelope picked in the strip: its shape moving in time, its
// three settings (each of which another source can move), Sync, dice, lock and a cross.
class LfoPane : public juce::Component
{
public:
    static constexpr int barHeight = 24, viewWidth = 180, cellWidth = 92;
    static constexpr int width = 8 + viewWidth + 8 + 3 * cellWidth + 8;

    LfoPane (Processor&, int index, SourceKind);

    void refresh (const Patch&, const Movers::Sources&);
    void setLit (Mover); // rings the settings moved by the tile under the mouse
    std::function<void (int)> onDuplicated; // with the copy's index

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // The shape, scrolling past a red dot that is where the LFO is now. For the envelope,
    // the loudness going in, with the gate's threshold across it.
    struct View : juce::Component, juce::SettableTooltipClient
    {
        explicit View (LfoPane&);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        LfoPane& pane;
        std::array<float, 160> history {}; // envelope only
        size_t written = 0;
    };

    bool isEnvelope() const { return kind == SourceKind::Envelope; }
    bool isOn() const { return index < patch.sourceCount && patch.source (index).isOn(); }
    const Lfo& lfo() const { return patch.sources[(size_t) index].lfo; }
    const Envelope& envelope() const { return patch.sources[(size_t) index].envelope; }
    Mover mover() const { return moverOf (index); }
    void changeLfo (const std::function<void (Lfo&)>&);
    void changeEnvelope (const std::function<void (Envelope&)>&);
    void showShapes();
    Dial& addDial (const juce::String& label, float initial, std::function<void (float)> changed);

    Processor& processor;
    const int index;
    const SourceKind kind;
    juce::String name;
    Patch patch;
    float live = 0.0f;
    double cycles = 0.0;
    Mover lit = Mover::None;
    PowerSquare power;
    IconButton remove;
    View view;
    std::vector<std::unique_ptr<Dial>> dials;
    std::vector<std::unique_ptr<MoverChip>> chips; // what moves each setting
    std::unique_ptr<OutlineButton> sync;
    IconButton dice, lock, duplicate;
};

// After the tiles: adds an LFO or an envelope.
class AddSourceTile : public juce::Component
{
public:
    static constexpr int width = 40;

    explicit AddSourceTile (Processor&);
    void refresh (const Patch&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Processor& processor;
    IconButton add;
    bool full = false;
};

// Turns an LFO or envelope on or off from wherever it is shown.
void switchSource (Processor&, int index);

} // namespace toil
