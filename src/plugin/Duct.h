#pragma once

#include "Controls.h"

namespace toil
{

// The modulation cables (chemin de câble). MODULATION is a shelf over the rack, and every
// LFO and envelope has an outlet on its bottom edge, which is also the top wall of the duct
// over the blocks. A source's cable drops from its outlet into a track of its own along the
// top of the duct, above the sound cables, runs to the gap beside each block it moves (the
// left gap for the left half of the knobs, the right gap for the right-hand column), comes
// down it, turns in along the channel above the knob's row and drops onto a plug: a tag
// beside the knob with the source's number, or E for an envelope. Every corner is cut at
// 45 degrees, and where a cable's way down passes another cable's run, the way down breaks.
// An envelope that follows a block has a cable the same way back, from that block's OUT
// jack to the IN socket beside the envelope's outlet.
//
// It is drawn over the whole panel but only takes the mouse on outlets, plugs and IN
// sockets. Hovering any of them lights that source's cable. An outlet: drag onto any knob,
// as from the tile's grip. A plug: drag up or down for
// depth, double-click to remove. An IN socket: drag onto a block's OUT jack (every one is
// outlined, and over one the cable is drawn where it would run) or the dry input, or onto
// the block itself; click for a menu.
class Duct : public juce::Component,
             public juce::TooltipClient
{
public:
    struct Run // one source's cable, or an envelope's cable from the block it follows
    {
        std::vector<std::vector<juce::Point<float>>> lines; // each from the outlet to one end
        juce::Path path;
        juce::Colour colour;
        bool lit = false;
        int group = -1;                       // a run never breaks against its own group
        std::vector<juce::Point<float>> gaps; // where another cable runs over it
        std::vector<std::pair<juce::Point<float>, bool>> arrows; // tip, pointing right; where it runs out of view
    };
    struct Plug // where a cable meets a block knob
    {
        int slot = -1;
        Knob knob {};
        Mover mover = Mover::None;
        float amount = 0.0f;
        int source = -1;
        juce::Rectangle<float> box;
        juce::String name, tag; // the source's name, and its number or E
    };
    struct Outlet // a source's outlet, on the shelf's edge
    {
        int source = -1;
        juce::Rectangle<float> box;
        bool patched = false, on = true;
        juce::String name;
    };
    struct Socket // an envelope's IN
    {
        int source = -1;
        juce::Rectangle<float> box;
        juce::Colour colour; // of the block it follows; transparent for the input
        juce::String tip;
    };
    struct Jack // an OUT an envelope's IN can follow, and the block it belongs to
    {
        int block = -1; // -1: the dry input
        juce::Rectangle<float> box;
        juce::Rectangle<int> pane; // empty for the dry input
    };

    // Everything in panel coordinates. The cables are clipped to the rack in view.
    // Repaints only what changed.
    void set (juce::Rectangle<int> rackView, std::vector<Run>, std::vector<Plug>, std::vector<Outlet>,
              std::vector<Socket>, std::vector<Jack>, bool fade);

    void setGrow (float); // after a roll, the cables draw themselves in from their outlets, 0 to 1

    // The source whose outlet, plug or IN socket is under the mouse, or -1.
    int hoveredSource() const;
    // While an envelope's IN is dragged over somewhere it would follow: that envelope, and
    // the block (-1 for the input). Otherwise -1, and the panel routes the patch as it is.
    std::pair<int, int> followPreview() const { return { previewSource, previewBlock }; }

    std::function<void (int source, int block)> onFollow; // block -1: the input
    std::function<void (int source)> onMenu;
    std::function<void (int slot, Knob, Mover, float amount)> onDepth; // Mover::None removes
    std::function<void()> onChange; // what's hovered, or the preview above, changed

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
    const Outlet* outletAt (juce::Point<int>) const;
    int plugAt (juce::Point<int>) const;
    int jackAt (juce::Point<int>) const; // an OUT under a dragged IN, by its jack or else its pane, or -1
    juce::Rectangle<int> drawnArea() const;

    juce::Rectangle<int> rackView;
    std::vector<Run> runs;
    std::vector<Plug> plugs;
    std::vector<Outlet> outlets;
    std::vector<Socket> sockets;
    std::vector<Jack> jacks;
    bool fade = false;
    float grow = 1.0f;
    int hoverPlug = -1, hoverOutlet = -1;
    bool holding = false; // a plug, for depth
    Plug held;
    int hover = -1, pressed = -1; // sockets, by source
    int pressedOutlet = -1;       // by source; dragged, it goes onto a knob like the tile's grip
    bool dragging = false;
    juce::Point<int> dragAt;
    int previewSource = -1, previewBlock = -1;
    int overJack = -1;
};

} // namespace toil
