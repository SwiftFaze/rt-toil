#pragma once

#include "Controls.h"
#include "Processor.h"

#include <optional>

namespace toil
{

void setSwitch (Processor&, const juce::String& parameter, bool on);

// The names a mover chip offers for a patch: "None", then each source.
juce::StringArray moverChoices (const Patch&);

// Adds a source of that kind to the end, for a mover chip's New LFO and New envelope.
Mover addSourceFor (Processor&, SourceKind);

// Lock buttons say what a click will do.
void showLock (IconButton&, bool locked, const juce::String& what);

// What a kind of block does, in a few words, for menus and tooltips.

// One block in the chain. Its title bar holds a power square, the name (the handle to
// move it) and a cross to remove it. Then its knobs and switches on the block grid, and a
// foot with its dice and lock, a reset and a minimise. Minimised, it folds to a strip.
class BlockPane : public juce::Component
{
public:
    // The grid every block follows: a cell for each knob, one more shared by all its
    // switches, at most three rows, and as few columns as that allows.
    static constexpr int barHeight = 24, cellWidth = 100, cellHeight = 64, footHeight = 24, edge = 8;
    static constexpr int height = barHeight + 3 * cellHeight + edge + footHeight;
    static constexpr int foldedWidth = 28, iconSize = 20;

    BlockPane (Processor&, int slot, Block);

    static int columnsFor (Block);
    static int widthFor (Block, bool folded);

    void refresh (const Patch&, const Movers::Sources& movers);
    void setLit (Mover m) { lit = m; } // rings the knobs moved by the tile under the mouse

    // Each moved knob, for the modulation cables: where it is in the pane, and its column.
    // Folded, every one is at the top of the strip, with column -1.
    struct Socket
    {
        Mover mover;
        Knob knob;
        float amount;
        juce::Point<int> centre;
        int radius, column;
        int rowTop; // the top of its row: the channel above its knobs, where its cable runs in
    };
    std::vector<Socket> sockets (const Patch&) const;
    // The knob an LFO or envelope in the hand is over, if any.
    std::optional<Knob> dropTarget() const;
    int slot() const { return index; }
    Block type() const { return kind; }

    std::function<void (BlockPane&, int x)> onLift;
    std::function<void()> onDrop;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    // The name: drag to move the block along the chain, double-click to minimise it.
    struct Bar : juce::Component, juce::SettableTooltipClient
    {
        explicit Bar (BlockPane&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        BlockPane& pane;
        bool lifted = false;
        int grabX = 0; // where on the pane it was picked up
    };

    // The block's colour as a square: filled while it's on, hollow while it's bypassed.
    struct Power : juce::Button
    {
        explicit Power (BlockPane&);
        void paintButton (juce::Graphics&, bool over, bool down) override;
        BlockPane& pane;
    };

    struct Cell
    {
        Knob knob;
        std::unique_ptr<Dial> dial;
        std::unique_ptr<MoverChip> chip;
    };

    void showFolded();

    Processor& processor;
    const int index;
    const Block kind;
    bool on = true, folded = false;
    Mover lit = Mover::None;
    juce::String name;
    Power power;
    Bar bar;
    IconButton remove;
    std::vector<Cell> cells;
    std::vector<std::unique_ptr<OutlineButton>> switches;
    IconButton dice, lock, reset, fold, duplicate;
};

// The patch cables, drawn over the rack, in the duct above the blocks. The duct has three
// floors: the modulation tracks along the top (the Duct draws those), the sound tracks under
// them, and a row for the jacks' labels that nothing crosses. Every block has one IN jack in
// the gap to its left and an OUT jack in the gap to its right, level with its title. All of
// a block's inputs land on its IN jack: a Switch or Mix block's second sound and a Feedback
// block's return too, side by side. The rack starts at the dry input and ends at OUT, where
// every block whose sound nothing else takes is mixed.
//
// Each cable keeps one track for its whole run, shared only with cables from the same jack
// or whose runs don't overlap; short runs nest under long ones. Every corner is cut at 45
// degrees, and where one cable's way down passes another's run, the way down breaks.
//
// Drag from a jack to a jack to patch: every jack the cable could go to is outlined, and
// over one the cable is drawn where it would run. What a cable becomes is decided by where
// it comes from: on a Switch or Mix block, a cable from an earlier block is its second
// sound; on a Feedback block, one from a later block (or OUT) is its return; anywhere else
// it is the input. Pull a cable off its IN end to unplug it, or click it and press Delete.
// Hovering a jack lights every cable into or out of it. Only jacks and cables take the
// mouse; everything else goes to the blocks underneath.
class CableBand : public juce::Component,
                  public juce::TooltipClient
{
public:
    static constexpr int modFloor = 20, soundFloor = 16, labelRow = 12;
    static constexpr int height = modFloor + soundFloor + 8 + labelRow; // 56
    static constexpr int lead = 28;     // the dry input's place before the first block
    static constexpr int gap = 32;      // between blocks: an OUT jack, a link, an IN jack
    static constexpr int jackSize = 10;
    static constexpr int jackY = height + BlockPane::barHeight / 2;

    explicit CableBand (Processor&);
    // Where each block's pane is, by place on screen. While a block is dragged, liftedFrom
    // is its slot and liftedTo where it would land: the cables show the patch as dropping
    // it there would leave it.
    void setLayout (std::vector<juce::Range<int>> panes, int liftedFrom = -1, int liftedTo = -1);
    // The part of the band in view, so a cable running out of it ends in an arrowhead.
    void setView (juce::Range<int>);
    // Where the sound cables run across a vertical line at x, so a modulation cable can
    // break there.
    std::vector<float> crossings (float x) const;
    void refresh (const Patch&);
    // Something outside the band is lit: every cable here fades.
    void setDimmed (bool);
    void setGrow (float); // after a roll, the cables draw themselves in, 0 to 1
    bool anyLit() const;
    // For the host check: how many pairs of cables from different jacks share a track where
    // their runs overlap. Always 0.
    int trackClashes() const;
    // The OUT jack under the mouse: its slot, -2 for the dry input, or -1. An envelope's
    // cable from there lights with it.
    int hoveredOut() const;

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusLost (FocusChangeType) override;
    juce::String getTooltip() override;

private:
    // In2 and Rtn are where a cable plugs in, not jacks of their own: both land on the IN jack.
    enum class Kind { Dry, In, In2, Out, Rtn, Mix };
    struct Jack
    {
        Kind kind = Kind::Dry;
        int slot = -1;
        bool operator== (const Jack& o) const { return kind == o.kind && slot == o.slot; }
        bool operator!= (const Jack& o) const { return ! (*this == o); }
        bool isSource() const { return kind == Kind::Dry || kind == Kind::Out || kind == Kind::Mix; }
        bool isInput() const { return kind == Kind::In || kind == Kind::In2 || kind == Kind::Rtn; }
    };
    struct Cable
    {
        static constexpr int plain = -1, dry = -2, faint = -3; // tones that aren't a block's
        Jack from, to;
        int tone = plain; // the slot of the block whose sound it carries, or one of the above
        bool dashed = false, removable = false;
        int track = -1;   // -1: a straight link between neighbours
        float landX = 0.0f;
        std::vector<juce::Point<float>> points;
        juce::Path path;
        std::vector<juce::Point<float>> gaps; // where another cable's run passes its way down
    };

    juce::Point<float> centre (Jack) const; // In2 and Rtn: the IN jack
    std::vector<Jack> jacks() const;
    std::optional<Jack> jackAt (juce::Point<int>) const;
    int cableAt (juce::Point<int>) const;               // a cable that can be taken out, or -1
    int cableInto (int slot, float nearX) const;        // the removable cable into a block nearest x, or -1
    // What a cable from source into that block would be, in that patch: its input, second
    // sound or return, or nothing when it can't go there.
    static std::optional<Jack> inputFor (const Patch&, Jack source, int slot);
    Patch base() const; // the patch as drawn under the cable in the hand
    void rebuild();
    bool accepts (Jack a, Jack b) const;
    void plug (Jack a, Jack b);
    void unplug (const Cable&);
    static void plugInto (Patch&, Jack source, Jack input);
    static void unplugFrom (Patch&, Jack input);
    bool lights (const Cable&) const;
    void showMenu (int slot);
    juce::String nameOf (Jack) const;

    Processor& processor;
    Patch patch, drawn; // drawn is the patch as shown, with a lifted block where it would land
    std::vector<juce::Range<int>> spans;
    juce::Range<int> view;
    std::vector<Cable> cables;
    std::optional<Jack> hover, dragSource, pickedUp;
    std::optional<Jack> preview, previewFrom; // over a jack that takes it: where the cable in the hand would plug in, and from what
    int hoverCable = -1, selected = -1, liftFrom = -1, liftTo = -1;
    juce::Point<int> dragAt;
    bool dragging = false, dimmed = false;
    float grow = 1.0f;
};

// The end of the chain: adds a block, and locks the chain so Random keeps its blocks.
// The menu of blocks to add, grouped by what they do, under target. at is the slot the new
// block takes; past the end adds it last.
void showAddBlockMenu (Processor&, juce::Component& target, int at);

class AddTile : public juce::Component
{
public:
    static constexpr int width = 64;

    explicit AddTile (Processor&);
    void refresh (const Patch&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Processor& processor;
    IconButton add;
    bool full = false;
};

} // namespace toil
