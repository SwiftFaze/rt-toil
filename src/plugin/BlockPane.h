#pragma once

#include "Controls.h"
#include "Processor.h"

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
const char* blurbOf (Block);

// One block in the chain. Its title bar holds a power square, the name (the handle to
// move it) and a cross to remove it. Then its knobs and switches on the block grid, and a
// foot with its dice and lock, a reset and a minimise. Minimised, it folds to a strip.
class BlockPane : public juce::Component
{
public:
    // The grid every block follows: a cell for each knob, one more shared by all its
    // switches, at most three rows, and as few columns as that allows.
    static constexpr int barHeight = 24, cellWidth = 100, cellHeight = 76, footHeight = 24, edge = 8;
    static constexpr int height = barHeight + 3 * cellHeight + edge + footHeight;
    static constexpr int foldedWidth = 28, iconSize = 20;

    BlockPane (Processor&, int slot, Block);

    static int columnsFor (Block);
    static int widthFor (Block, bool folded);

    void refresh (const Patch&, const Movers::Sources& movers);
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
    juce::String name;
    Power power;
    Bar bar;
    IconButton remove;
    std::vector<Cell> cells;
    std::vector<std::unique_ptr<OutlineButton>> switches;
    IconButton dice, lock, reset, fold;
};

// The strip above the chain where the patch cables run. Every block has a jack at its
// top. Click one to choose where that block takes its sound from, or drag from one jack
// to a later one. A Feedback block's jack also says what it sends back. Blocks whose
// sound nothing takes run on to OUT, where they are mixed.
class CableBand : public juce::Component,
                  public juce::SettableTooltipClient
{
public:
    static constexpr int height = 18;

    explicit CableBand (Processor&);
    // Where each block's pane is, by place on screen, and where the chain ends. While a
    // block is dragged, liftedFrom is its slot and liftedTo where it would land: the
    // cables show the patch as dropping it there would leave it.
    void setLayout (std::vector<juce::Range<int>> panes, int end, int liftedFrom = -1, int liftedTo = -1);
    void refresh (const Patch&);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    static constexpr int dryJack = -1, outJack = -2, noJack = -3;

    int jackAt (juce::Point<int>) const;
    juce::Point<float> jackPoint (int jack) const;
    void showMenu (int slot);
    void connect (int from, int to);

    Processor& processor;
    Patch patch;
    std::vector<juce::Range<int>> spans;
    int end = 0, hover = noJack, dragFrom = noJack, liftFrom = -1, liftTo = -1;
    juce::Point<int> dragAt;
    bool dragging = false;
};

// The end of the chain: adds a block, and locks the chain so Random keeps its blocks.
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
    IconButton add, lock;
    bool full = false;
};

} // namespace toil
