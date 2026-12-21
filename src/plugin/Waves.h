#pragma once

#include "Controls.h"
#include "Processor.h"

namespace toil
{

// The last six seconds of what comes out, coloured by the module that's changing it,
// with a lane for each slot in the chain and a tick where each new sound began. With a sample
// loaded, the whole sample runs along the top.
class SourceStrip : public juce::Component,
                    public juce::SettableTooltipClient
{
public:
    explicit SourceStrip (Processor&);
    void setDropping (bool);
    void setSweep (float); // a red playhead across it, 0 to 1, after a roll; negative for none
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    Processor& processor;
    bool dropping = false;
    float sweep = -1.0f;
};

// The recorded take. Click to play from there, drag to select a piece, scroll to zoom,
// drag the selection out to Live.
class TakeWave : public juce::Component,
                 public juce::SettableTooltipClient
{
public:
    explicit TakeWave (Processor&);
    void refresh();
    bool hasSelection() const { return selection.getLength() > 0.0; }
    void dragOut(); // the selection, or else the whole take

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    double timeAt (float x) const;
    float xOf (double time) const;
    bool onSelection (float x) const;

    Processor& processor;
    juce::Range<double> view, selection; // seconds
    juce::File shown;
    juce::File cut; // the last piece saved, so dragging it twice doesn't save it twice
    juce::Range<double> cutRange;
    double grabbed = 0.0;
    bool draggingOut = false, selecting = false;
};

// A box to drag from, for the whole take or the selected piece.
class DragTile : public juce::Component,
                 public juce::SettableTooltipClient
{
public:
    explicit DragTile (TakeWave&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    TakeWave& wave;
    bool started = false;
};

} // namespace toil
