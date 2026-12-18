#pragma once

#include "Controls.h"

namespace toil
{

// The cable tray (chemin de câble) between the rack and the MODULATION strip. Every LFO
// and envelope has a lane in it. A source's cable rises from its tile into its lane, runs
// along, and climbs out under each block it moves, into a socket on the block's foot.
// An envelope that follows a block has a cable the other way, from that block's foot
// down to the IN socket on the envelope's tile.
//
// It is drawn over the whole panel but only takes the mouse on the envelope IN sockets:
// drag one onto a block to follow it, pull it off to follow the input again, click it
// for a menu, double-click it to go back to the input.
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
    struct Socket // an envelope's IN
    {
        int source = -1;
        juce::Rectangle<float> box;
        juce::Colour colour; // of the block it follows; transparent for the input
        juce::String tip;
    };

    // Everything in panel coordinates. Repaints only what changed.
    void set (juce::Rectangle<int> tray, std::vector<Run>, std::vector<Socket>);

    // The block under a point, and its outline, or -1.
    std::function<int (juce::Point<int>, juce::Rectangle<int>&)> blockAt;
    std::function<void (int source, int block)> onFollow; // block -1: the input
    std::function<void (int source)> onMenu;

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
    juce::Rectangle<int> drawnArea() const;

    juce::Rectangle<int> tray;
    std::vector<Run> runs;
    std::vector<Socket> sockets;
    int hover = -1, pressed = -1; // sources
    bool dragging = false;
    juce::Point<int> dragAt;
    juce::Rectangle<int> target;
};

} // namespace toil
