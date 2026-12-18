#pragma once

#include "Controls.h"

namespace toil
{

// The modulation cables (chemin de câble). Every LFO and envelope has a lane. A source's
// cable rises from its tile into the tray under the rack, runs left to the trunk at the
// rack's edge, climbs it to the band above the blocks where the audio cables run, and
// drops down the gap left of each knob it moves, into a plug beside the knob. An envelope
// that follows a block has a cable the other way, from that block's OUT jack down to the
// IN socket on the envelope's tile.
//
// It is drawn over the whole panel but only takes the mouse on plugs and IN sockets.
// A plug: drag up or down for depth, double-click to remove. An IN socket: drag onto a
// block to follow it, pull it off to follow the input again, click for a menu.
class Duct : public juce::Component,
             public juce::TooltipClient
{
public:
    static constexpr int height = 22;

    struct Run
    {
        juce::Path path;
        juce::Colour colour;
        bool lit = false;                     // its tile is under the mouse
        std::vector<juce::Point<float>> ends; // where it plugs in
    };
    struct Plug // where a cable meets a block knob
    {
        int slot = -1;
        Knob knob {};
        Mover mover = Mover::None;
        float amount = 0.0f;
        juce::Rectangle<float> box;
        juce::String name; // of the source
    };
    struct Socket // an envelope's IN
    {
        int source = -1;
        juce::Rectangle<float> box;
        juce::Colour colour; // of the block it follows; transparent for the input
        juce::String tip;
    };

    // Everything in panel coordinates. Repaints only what changed.
    void set (juce::Rectangle<int> trunk, juce::Rectangle<int> tray, std::vector<Run>, std::vector<Plug>, std::vector<Socket>);

    // The block under a point, and its outline, or -1.
    std::function<int (juce::Point<int>, juce::Rectangle<int>&)> blockAt;
    std::function<void (int source, int block)> onFollow; // block -1: the input
    std::function<void (int source)> onMenu;
    std::function<void (int slot, Knob, Mover, float amount)> onDepth; // Mover::None removes

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    juce::String getTooltip() override;

private:
    const Socket* socketAt (juce::Point<int>) const;
    int plugAt (juce::Point<int>) const;
    juce::Rectangle<int> drawnArea() const;

    juce::Rectangle<int> trunk, tray;
    std::vector<Run> runs;
    std::vector<Plug> plugs;
    int hoverPlug = -1;
    bool holding = false; // a plug, for depth
    Plug held;
    std::vector<Socket> sockets;
    int hover = -1, pressed = -1; // sources
    bool dragging = false;
    juce::Point<int> dragAt;
    juce::Rectangle<int> target;
};

} // namespace toil
