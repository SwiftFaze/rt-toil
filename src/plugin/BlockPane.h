#pragma once

#include "Controls.h"
#include "Processor.h"

namespace toil
{

void setSwitch (Processor&, const juce::String& parameter, bool on);

// One sound block: its switch and name, which is also the handle to reorder it, its
// knobs, and its own dice and lock.
class BlockPane : public juce::Component
{
public:
    static constexpr int barHeight = 28, cellHeight = 92, footHeight = 36;
    static constexpr int height = barHeight + 3 * cellHeight + footHeight;

    BlockPane (Processor&, int block);

    // automated: the patch comes from an automated roll, not from the parameters.
    void refresh (const Patch&, const Movers::Sources& movers, bool automated);
    int block() const { return index; }

    std::function<void (BlockPane&, int x)> onLift;
    std::function<void()> onDrop;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    // The title bar: click to switch the block, drag to move it.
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
        std::unique_ptr<Dial> dial;
        std::unique_ptr<MoverChip> chip;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };

    Processor& processor;
    const int index;
    bool on = true;
    Bar bar;
    std::vector<Cell> cells;
    IconButton dice, lock;
    std::unique_ptr<OutlineButton> sync;
};

} // namespace toil
