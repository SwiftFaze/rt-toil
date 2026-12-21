#pragma once

#include "Controls.h"

namespace toil
{

// The modulation cables (chemin de câble). Every LFO and envelope has a lane. A source's
// cable leaves the bottom of its tile into the tray under the MODULATION strip, runs left
// to the margin, climbs it, and runs along the top of the band over the blocks with the
// audio cables. It comes down in the gap left of each block it moves, turns in above its
// knob's row and drops into a plug beside the knob. Where it passes under another cable
// it breaks. An envelope that follows a block has a cable the same way back, from that
// block's OUT jack to the IN socket on the envelope's tile.
//
// It is drawn over the whole panel but only takes the mouse on plugs and IN sockets.
// A plug: drag up or down for depth, double-click to remove. An IN socket: drag onto a
// block to follow it, pull it off to follow the input again, click for a menu.
class Duct : public juce::Component,
             public juce::TooltipClient
{
public:
    static constexpr int height = 20; // a lane every 2px for all eight sources

    struct Run
    {
        juce::Path path;
        juce::Path inRack; // its drops and turn-ins, clipped to the part of the rack in view
        juce::Colour colour;
        bool lit = false;                     // its tile is under the mouse
        std::vector<juce::Point<float>> ends; // where it plugs in
        std::vector<juce::Point<float>> gaps; // where another cable runs over it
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
    void set (juce::Rectangle<int> rackView, juce::Rectangle<int> tray, std::vector<Run>, std::vector<Plug>, std::vector<Socket>);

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

    juce::Rectangle<int> rackView, tray;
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
