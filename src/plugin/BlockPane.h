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

// One block in the chain: its switch and name, which is also the handle to move it, a
// button to fold it down, a cross to remove it, its knobs and switches, and its own dice,
// reset and lock. Folded, it is a narrow strip with its name up the side.
class BlockPane : public juce::Component
{
public:
    static constexpr int barHeight = 28, cellHeight = 86, footHeight = 36;
    static constexpr int height = barHeight + 3 * cellHeight + footHeight;
    static constexpr int narrow = 170, wide = 255; // two columns of knobs, or three
    static constexpr int foldedWidth = 40;

    BlockPane (Processor&, int slot, Block);

    static int widthFor (Block);
    int width() const { return folded ? foldedWidth : widthFor (kind); }

    void refresh (const Patch&, const Movers::Sources& movers);
    int slot() const { return index; }
    Block type() const { return kind; }

    std::function<void (BlockPane&, int x)> onLift;
    std::function<void()> onDrop;
    std::function<void()> onFold; // it was folded or opened out, so it has a new width

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    // The title bar: click to switch the module, drag to move it.
    struct Bar : juce::Component, juce::SettableTooltipClient
    {
        explicit Bar (BlockPane&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        BlockPane& pane;
        bool lifted = false;
        int grabX = 0; // where on the pane it was picked up
    };

    struct Cell
    {
        Knob knob;
        std::unique_ptr<Dial> dial;
        std::unique_ptr<MoverChip> chip;
    };

    int columns() const;
    void showFolded();

    Processor& processor;
    const int index;
    const Block kind;
    bool on = true, folded = false;
    juce::String name;
    Bar bar;
    IconButton fold, remove;
    std::vector<Cell> cells;
    std::vector<std::unique_ptr<OutlineButton>> switches;
    IconButton dice, reset, lock;
};

// The strip above the chain where the patch cables run. Every block has a jack at its
// top. Click one to choose where that block takes its sound from, or drag from one jack
// to a later one. A Feedback block's jack also says what it sends back. Switch and Mix
// have a second jack, with a dot in it, for their other sound. Blocks whose sound
// nothing takes run on to OUT, where they are mixed.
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
    // Jacks: a block's slot, secondJack + slot for a Switch or Mix block's second one, or
    // one of the ends.
    static constexpr int dryJack = -1, outJack = -2, noJack = -3, secondJack = 100;

    int jackAt (juce::Point<int>) const;
    juce::Point<float> jackPoint (int jack) const;
    void showMenu (int jack);
    void connect (int from, int to);

    bool hasSecond (int slot) const { return slot >= 0 && slot < wiring.count && hasSecondInput (wiring.module (slot).type); }
    void rewire();

    Processor& processor;
    Patch patch;
    Patch wiring; // what is drawn: the patch, or while a block is dragged, where it would land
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
