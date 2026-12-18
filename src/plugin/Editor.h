#pragma once

#include "BlockPane.h"
#include "LfoPane.h"
#include "Waves.h"

namespace toil
{

// The red spine down the left side. All of it is the Random button.
class Obi : public juce::Button
{
public:
    Obi();
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// The caution chevrons at its foot, which switch between dark and light. They crawl
// while the mouse is over them.
class Chevrons : public juce::Button,
                 private juce::Timer
{
public:
    Chevrons();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseEnter (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    float offset = 0.0f, speed = 0.0f;
};

// OTT's power square, in the corner of its dial in the OUTPUT frame.
class OttSwitch : public juce::Button
{
public:
    OttSwitch();
    bool on = false;
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// Everything on screen, at a fixed size. The editor scales it.
class Panel : public juce::Component,
              public juce::FileDragAndDropTarget,
              public juce::DragAndDropContainer,
              private juce::Timer
{
public:
    static constexpr int width = 1280, height = 800;

    explicit Panel (Processor&);
    ~Panel() override;

    void refresh();
    void setLight (bool);
    void pickSource (int);       // shows that LFO's or envelope's settings in the strip
    void showTargetsOf (int);    // rings what a source moves, as if its tile were hovered; -1 stops

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { strip.setDropping (true); }
    void fileDragExit (const juce::StringArray&) override { strip.setDropping (false); }
    void filesDropped (const juce::StringArray&, int, int) override;

    // While an LFO is dragged, every knob that would take it shows a faint ring.
    void dragOperationStarted (const juce::DragAndDropTarget::SourceDetails&) override { repaint(); }
    void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override { repaint(); }

private:
    struct GlobalDial
    {
        GlobalDial (Processor&, const juce::String& parameter, const juce::String& label);
        Dial dial;
        juce::SliderParameterAttachment attachment;
    };

    void timerCallback() override { refresh(); }
    void showMovement (GlobalDial&, MoverChip&, Global, const Movers::Sources&, const juce::StringArray& names);
    void rebuildPanes (const Patch&);
    void layOutBlocks();
    void layOutSources();
    void liftBlock (BlockPane&, int x);
    void dropBlock();
    void showFavourites();
    void chooseSample();
    void showTakesMenu();

    Processor& processor;
    Look look;
    juce::Image texture;

    Obi obi;
    Chevrons chevrons;
    Patch shown;
    bool shownIsFavourite = false;

    IconButton back, forward, star, list, reset;
    Segments source;
    IconButton playSample;
    OutlineButton capture, load;
    SourceStrip strip;

    // The chain, scrolling sideways past five modules. Panes are by slot. While one is
    // being dragged, screenOrder says where each is shown.
    juce::Viewport rack;
    juce::Component rackHolder;
    std::vector<std::unique_ptr<BlockPane>> panes;
    // The MODULATION strip: a tile for each source, and the settings of the picked one.
    std::vector<std::unique_ptr<SourceTile>> tiles;
    std::vector<std::unique_ptr<LfoPane>> lfoPanes;
    int pickedSource = 0, forcedTargets = -1;
    Mover lit = Mover::None;
    std::vector<int> chainShape, sourceShape; // the kinds the panes were built for
    std::vector<bool> folds;                  // which blocks are minimised, by slot
    std::vector<size_t> screenOrder;
    AddTile addTile;
    CableBand cables;
    AddSourceTile addSourceTile;
    OttSwitch ottSwitch;
    BlockPane* lifted = nullptr;

    GlobalDial range, morphTime, keepHits, mix, output, ott;
    MoverChip mixChip, morphTimeChip, keepHitsChip, ottChip, rangeChip;
    Segments morph;

    OutlineButton record;
    IconButton playTake, folder;
    TakeWave wave;
    DragTile dragTile;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this, 900 };
};

class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor (Processor&);
    void resized() override;
    Panel panel;
};

} // namespace toil
