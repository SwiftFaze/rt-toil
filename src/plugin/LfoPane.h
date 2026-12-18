#pragma once

#include "Controls.h"
#include "Processor.h"

namespace toil
{

// One LFO or envelope: its switch, how many knobs it moves (click for which), its shape
// moving in time, its settings, a cross to take it out, and its own dice and lock. Sits
// where the modules do, on the LFO page.
class LfoPane : public juce::Component
{
public:
    static constexpr int barHeight = 28, cellHeight = 92, footHeight = 36;

    static constexpr int width = 184;

    LfoPane (Processor&, int index, SourceKind);

    void refresh (const Patch&, const Movers::Sources&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // The title bar: click to switch it on or off.
    struct Bar : juce::Component, juce::SettableTooltipClient
    {
        explicit Bar (LfoPane&);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        LfoPane& pane;
    };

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

    // Who it moves, by name.
    struct Target
    {
        juce::String name;
        int block; // for the colour. -1 for Mix and Morph time
        bool operator== (const Target& o) const { return name == o.name && block == o.block; }
    };

    // "→ 3" in the title bar: how many things it moves. Click for the list. Nothing at all
    // while it moves nothing.
    struct Moves : juce::Component, juce::SettableTooltipClient
    {
        explicit Moves (LfoPane&);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        LfoPane& pane;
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
    std::vector<Target> targets;
    Bar bar;
    Moves moves;
    IconButton remove;
    View view;
    std::vector<std::unique_ptr<Dial>> dials;
    std::vector<std::unique_ptr<MoverChip>> chips; // what moves each setting
    std::unique_ptr<OutlineButton> sync;
    IconButton dice, lock;
};

// The end of the LFO page: adds an LFO or an envelope.
class AddSourceTile : public juce::Component
{
public:
    static constexpr int width = 64;

    explicit AddSourceTile (Processor&);
    void refresh (const Patch&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Processor& processor;
    IconButton add;
    bool full = false;
};

} // namespace toil
