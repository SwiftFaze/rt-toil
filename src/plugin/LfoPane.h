#pragma once

#include "Controls.h"
#include "Processor.h"

namespace toil
{

// One LFO, or the envelope when index is numLfos: its switch, its shape moving in time,
// its settings, the knobs it moves, and its own dice and lock. Sits where the blocks do,
// on the LFO page.
class LfoPane : public juce::Component
{
public:
    static constexpr int barHeight = 28, cellHeight = 92, footHeight = 36;

    LfoPane (Processor&, int index);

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

    bool isEnvelope() const { return index == numLfos; }
    bool isOn() const { return isEnvelope() ? patch.envelope.on : patch.lfo[(size_t) index].on; }
    Mover mover() const { return isEnvelope() ? Mover::Envelope : lfoMover (index); }
    void changeLfo (const std::function<void (Lfo&)>&);
    void changeEnvelope (const std::function<void (Envelope&)>&);
    void showShapes();
    Dial& addDial (const juce::String& name, float initial, std::function<void (float)> changed);

    Processor& processor;
    const int index;
    Patch patch;
    float live = 0.0f;
    double cycles = 0.0;
    std::vector<Target> targets;
    Bar bar;
    View view;
    std::vector<std::unique_ptr<Dial>> dials;
    std::unique_ptr<OutlineButton> sync;
    IconButton dice, lock;
};

} // namespace toil
