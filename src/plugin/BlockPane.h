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
        int rowTop; // the top of its row: the space between knob rows, where its cable runs in
    };
    std::vector<Socket> sockets (const Patch&) const;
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

// The patch cables, drawn over the rack. Every block has an IN jack in the gap to its left
// and an OUT jack in the gap to its right, level with its title; a Feedback block also has
// a return jack (RTN) above it, and Switch and Mix a second input (IN 2). The rack starts at the dry input and ends at OUT, where
// every block whose sound nothing else takes is mixed. Drag from a jack to a jack to patch.
// Pull a cable off its IN or RTN end to unplug it, or click it and press Delete.
// Only jacks and cables take the mouse; everything else goes to the blocks underneath.
class CableBand : public juce::Component,
                  public juce::TooltipClient
{
public:
    // The band above the blocks: modulation lanes along the top, then the audio branches.
    static constexpr int height = 36, modLanes = 18;
    static constexpr int lead = 28;     // the dry input's place before the first block
    static constexpr int gap = 32;      // between blocks: an OUT jack, a link, an IN jack
    static constexpr int jackSize = 10;
    static constexpr int jackY = height + BlockPane::barHeight / 2;

    explicit CableBand (Processor&);
    // Where each block's pane is, by place on screen. While a block is dragged, liftedFrom
    // is its slot and liftedTo where it would land: the cables show the patch as dropping
    // it there would leave it.
    void setLayout (std::vector<juce::Range<int>> panes, int liftedFrom = -1, int liftedTo = -1);
    // Where the audio cables cross a vertical line at x, so a modulation cable can break there.
    std::vector<float> crossings (float x) const;
    void refresh (const Patch&);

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
    enum class Kind { Dry, In, In2, Out, Rtn, Mix }; // In2: a Switch or Mix block's second sound
    struct Jack
    {
        Kind kind = Kind::Dry;
        int slot = -1;
        bool operator== (const Jack& o) const { return kind == o.kind && slot == o.slot; }
        bool operator!= (const Jack& o) const { return ! (*this == o); }
        bool isSource() const { return kind == Kind::Dry || kind == Kind::Out || kind == Kind::Mix; }
    };
    struct Cable
    {
        static constexpr int plain = -1, dry = -2, faint = -3; // tones that aren't a block's
        Jack from, to;
        int tone = plain; // the slot of the block whose sound it carries, or one of the above
        bool dashed = false, removable = false;
        juce::Path path;
    };

    juce::Point<float> centre (Jack) const;
    std::vector<Jack> jacks() const;
    std::optional<Jack> jackAt (juce::Point<int>) const;
    int cableAt (juce::Point<int>) const; // a cable that can be taken out, or -1
    int cableInto (Jack) const;           // the removable cable plugged into an IN or RTN, or -1
    void rebuild();
    bool accepts (Jack a, Jack b) const;
    void plug (Jack a, Jack b);
    void unplug (const Cable&);
    void showMenu (int slot);
    juce::String nameOf (Jack) const;

    Processor& processor;
    Patch patch, drawn; // drawn is the patch as shown, with a lifted block where it would land
    std::vector<juce::Range<int>> spans;
    std::vector<Cable> cables;
    std::optional<Jack> hover, dragSource, pickedUp;
    int hoverCable = -1, selected = -1, liftFrom = -1, liftTo = -1;
    juce::Point<int> dragAt;
    bool dragging = false;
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
