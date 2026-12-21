#pragma once

#include "BlockPane.h"
#include "Duct.h"
#include "Settings.h"
#include "LfoPane.h"
#include "Waves.h"

namespace toil
{

// The red spine down the left side. All of it is the Random button. Held down it turns
// ink with red letters. After a roll, RANDOM spins like a slot reel and its letters land
// one by one, from R to M.
class Obi : public juce::Button
{
public:
    Obi();
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void setRoll (double elapsedMs); // since the roll; past the end, at rest
    std::function<void()> onEnter;

private:
    double roll = 1.0e9;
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
    void crawl() { startTimerHz (60); }   // the obi is under the mouse: crawl with it
    std::function<bool()> crawlWhile;    // and keep crawling while this says so

private:
    void timerCallback() override;
    float offset = 0.0f, speed = 0.0f;
};

// In place of the rack's scrollbar, when the chain is wider than the rack: the whole chain
// as a segment per block in its colour, and a bracket round the part in view. Drag the
// bracket, or click a block's segment to bring it into view.
class ChainMap : public juce::Component
{
public:
    struct Segment
    {
        juce::Range<int> span; // in the rack
        juce::Colour colour;
    };
    void set (std::vector<Segment>, int chainWidth, juce::Range<int> visible);
    std::function<void (int viewX)> onScroll;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    float scale() const { return chainWidth > 0 ? (float) getWidth() / (float) chainWidth : 1.0f; }
    std::vector<Segment> segments;
    int chainWidth = 0, grabbedAt = 0;
    juce::Range<int> visible;
};

// Everything on screen, at a fixed size. The editor scales it.
// Over the rack and the frames while the host has the plugin switched off. Clicks go
// through: it can still be edited.
class SwitchedOff : public juce::Component
{
public:
    SwitchedOff() { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
};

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
    void dragBlockTo (int slot, int x); // for the host check: lift a block, put its left edge at x, drop it
    void scrollRackTo (int x);          // for the host check: as if the rack's scrollbar were dragged
    void showSettings (bool);           // the settings page, over the rack and the frames
    void showRollAt (double ms);        // for the host check: the roll, frozen that long after the press
    // For the host check, both always 0: sound cables from different jacks sharing a track
    // where they overlap, and modulation cables turning in across another cable's way down.
    int trackClashes() const { return cables.trackClashes(); }
    int turnInCrossings() const { return turnCrossings; }

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { strip.setDropping (true); }
    void fileDragExit (const juce::StringArray&) override { strip.setDropping (false); }
    void filesDropped (const juce::StringArray&, int, int) override;

    // While an LFO is dragged, every knob that would take it shows a faint ring.
    void dragOperationStarted (const juce::DragAndDropTarget::SourceDetails&) override { repaint(); refresh(); }
    void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override { repaint(); refresh(); }

private:
    struct GlobalDial
    {
        GlobalDial (Processor&, const juce::String& parameter, const juce::String& label);
        Dial dial;
        juce::SliderParameterAttachment attachment;
    };

    void timerCallback() override { refresh(); }
    // The roll: 650 ms of the obi's reel, the catalogue number rolling like an odometer, a
    // red playhead over the wave and the cables drawing themselves in.
    static constexpr double rollLength = 700.0;
    void startRoll();
    void rollFrame();
    struct Frames : juce::Timer
    {
        std::function<void()> tick;
        void timerCallback() override { tick(); }
    };
    Frames rollFrames;
    double rollStarted = -1.0;
    double frozenRoll = -1.0; // for the host check: the roll held at that moment
    int turnCrossings = 0;
    void showMovement (GlobalDial&, MoverChip&, Global, const Movers::Sources&, const juce::StringArray& names);
    void rebuildPanes (const Patch&);
    void layOutBlocks();
    void layOutSources();
    void updateDuct (const Patch&, int hovered, int dragged);
    void showFollowMenu (int envelope);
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

    IconButton back, forward, star, list, reset, gear;
    Segments source;
    IconButton playSample;
    OutlineButton capture, load;
    SourceStrip strip;

    // The chain, scrolling sideways past five modules. Panes are by slot. While one is
    // being dragged, screenOrder says where each is shown.
    // The rack, which tells when it scrolls.
    struct Rack : juce::Viewport
    {
        std::function<void()> onScroll;
        void visibleAreaChanged (const juce::Rectangle<int>&) override
        {
            if (onScroll != nullptr && ! scrolling)
            {
                const juce::ScopedValueSetter<bool> busy (scrolling, true);
                onScroll();
            }
        }
        bool scrolling = false;
    };
    Rack rack;
    juce::Component rackHolder;
    ChainMap chainMap;
    // The order of the modulation tracks with the fewest crossings, for the cables last routed.
    juce::String trackKey;
    std::vector<int> trackOrder;
    std::vector<std::unique_ptr<BlockPane>> panes;
    // The MODULATION strip: a tile for each source, and the settings of the picked one.
    std::vector<std::unique_ptr<SourceTile>> tiles;
    std::vector<std::unique_ptr<LfoPane>> lfoPanes;
    int pickedSource = 0, forcedTargets = -1;
    Duct duct;
    Mover lit = Mover::None;
    std::vector<int> chainShape, sourceShape; // the kinds the panes were built for
    std::vector<bool> folds;                  // which blocks are minimised, by slot
    std::vector<size_t> screenOrder;
    AddTile addTile;
    std::vector<std::unique_ptr<IconButton>> insertButtons; // a + in the gap before each block
    CableBand cables;
    AddSourceTile addSourceTile;
    BlockPane* lifted = nullptr;

    OutlineButton reroll, reorder; // Random's job on the blocks you have: new settings, or a new order
    IconButton chainLock;
    GlobalDial morphTime, keepHits, mix, output;
    MoverChip mixChip, morphTimeChip, keepHitsChip;
    Segments morph;

    OutlineButton record;
    IconButton playTake, folder;
    TakeWave wave;
    DragTile dragTile;

    std::unique_ptr<juce::FileChooser> chooser;
    SwitchedOff switchedOff;
    SettingsPage settingsPage;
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
