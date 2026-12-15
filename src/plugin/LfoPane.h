#pragma once

#include "Controls.h"
#include "Processor.h"

namespace toil
{

// One LFO, or Level when index is numLfos: its shape moving in time, its settings, how
// many knobs it moves, and its own dice and lock. Sits where the blocks do, on the LFO page.
class LfoPane : public juce::Component
{
public:
    static constexpr int barHeight = 28, cellHeight = 92, footHeight = 36;

    LfoPane (Processor&, int index);

    void refresh (const Patch&, const Movers::Sources&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // The shape, scrolling past a red dot that is where the LFO is now.
    struct View : juce::Component, juce::SettableTooltipClient
    {
        explicit View (LfoPane&);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        LfoPane& pane;
        std::array<float, 160> history {}; // Level only
        size_t written = 0;
    };

    bool isLevel() const { return index == numLfos; }
    void changeLfo (const std::function<void (Lfo&)>&);
    void changeLevel (const std::function<void (LevelFollow&)>&);
    void showShapes();
    Dial& addDial (const juce::String& name, float initial, std::function<void (float)> changed);

    Processor& processor;
    const int index;
    Patch patch;
    float live = 0.0f;
    double cycles = 0.0;
    int users = 0;
    View view;
    std::vector<std::unique_ptr<Dial>> dials;
    std::unique_ptr<OutlineButton> sync;
    IconButton dice, lock;
};

} // namespace toil
