#include "Editor.h"

#include <map>
#include <numeric>
#include <tuple>

namespace toil
{

namespace
{
constexpr int obiWidth = 92, chevronHeight = 72, pad = 16, gap = 8;
constexpr int buttonSize = 28; // every button in the head and the deck
constexpr int headHeight = 56, stripHeight = 100;
// The MODULATION shelf over the rack. Its bottom edge is the top wall of the duct, where
// the sources' outlets are.
constexpr int modTop = headHeight + stripHeight + gap, modHeight = 120;
constexpr int blocksTop = modTop + modHeight;
constexpr int rackHeight = CableBand::height + BlockPane::height; // the cables run along the top
constexpr int deckHeight = 64;
// RANDOM, MORPH and OUTPUT: the shelf under the rack, with air between, and 8px over the deck.
constexpr int globalsHeight = 106, globalsTop = Panel::height - deckHeight - gap - globalsHeight;
constexpr int mapHeight = 12, mapTop = (blocksTop + rackHeight + globalsTop - mapHeight) / 2;
constexpr int contentLeft = obiWidth + pad, contentWidth = Panel::width - contentLeft - pad;
constexpr int rackLeft = contentLeft, rackWidth = contentWidth;
constexpr int cellWidth = 92, cellGap = 4, dialHeight = 70, chipHeight = 16;

// Nothing global floats: every control outside a block or a source sits in a frame named
// for what it acts on.
struct Frames
{
    juce::Rectangle<int> input, modulation, random, morph, output;
};

Frames frames()
{
    Frames f;
    constexpr int inputWidth = 8 + 152 + 6 + buttonSize + 6 + 100 + 6 + 76 + 8;
    f.input = { contentLeft + contentWidth - inputWidth, 14, inputWidth, headHeight - 16 };
    f.modulation = { contentLeft, modTop, contentWidth, modHeight };
    // The three along the bottom: the same edges as the rest, the same gap between them,
    // MORPH taking what RANDOM and OUTPUT leave.
    constexpr int randomWidth = railLabelWidth + 2 * cellWidth + 6 + 6 + buttonSize + 8;
    constexpr int outputWidth = railLabelWidth + 3 * cellWidth + 2 * cellGap + 8;
    f.random = { contentLeft, globalsTop, randomWidth, globalsHeight };
    f.output = { contentLeft + contentWidth - outputWidth, globalsTop, outputWidth, globalsHeight };
    f.morph = { f.random.getRight() + gap, globalsTop, f.output.getX() - gap - f.random.getRight() - gap, globalsHeight };
    return f;
}

// Where a shelf's controls go: right of its name, the given height centred up and down.
juce::Rectangle<int> inside (juce::Rectangle<int> shelf, int high)
{
    return shelf.withTrimmedLeft (railLabelWidth).withTrimmedRight (8).withSizeKeepingCentre (shelf.getWidth() - railLabelWidth - 8, high);
}

// INPUT, in the head, has no room for a title bar: its name is set into the top rule.
juce::Rectangle<int> insideRule (juce::Rectangle<int> frame)
{
    return frame.withTrimmedTop (8).withTrimmedBottom (4).reduced (8, 0);
}

void drawRuleFrame (juce::Graphics& g, const Palette& p, juce::Rectangle<int> r, const juce::String& title)
{
    const auto font = labelFont();
    const auto titleWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, title));
    const auto titleLeft = r.getX() + 10, titleRight = titleLeft + titleWidth + 8;
    g.setColour (p.line);
    g.fillRect (r.getX(), r.getY(), titleLeft - r.getX(), 1);
    g.fillRect (titleRight, r.getY(), r.getRight() - titleRight, 1);
    g.fillRect (r.getX(), r.getBottom() - 1, r.getWidth(), 1);
    g.fillRect (r.getX(), r.getY(), 1, r.getHeight());
    g.fillRect (r.getRight() - 1, r.getY(), 1, r.getHeight());
    g.setColour (p.dim);
    g.setFont (font);
    g.drawText (title, titleLeft + 4, r.getY() - 6, titleWidth + 2, 12, juce::Justification::centredLeft, false);
}

// Faint print grain, so the flat areas don't look like a screen.
juce::Image makeGrain()
{
    juce::Image image (juce::Image::ARGB, 128, 128, true);
    juce::Random random (11);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 128; ++x)
            image.setPixelAt (x, y, (random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (random.nextFloat() * 0.035f));
    return image;
}

juce::String describe (const Patch& patch)
{
    juce::StringArray names;
    for (int i = 0; i < patch.count; ++i)
        if (patch.module (i).on)
            names.add (infoOf (patch.module (i).type).name);
    return catalogueNumber (patch.number) + "   " + names.joinIntoString (", ");
}
}

//==============================================================================

Obi::Obi() : Button ("Random")
{
    setTooltip ("A new sound (R)");
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Obi::mouseEnter (const juce::MouseEvent& e)
{
    Button::mouseEnter (e);
    if (onEnter)
        onEnter();
}

void Obi::setRoll (double elapsedMs)
{
    roll = elapsedMs;
    repaint();
}

void Obi::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& p = paletteOf (*this);
    g.fillAll (down ? obiInk : p.red);
    const auto ink = down ? p.red : obiInk;

    const juce::Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi).translated (0.0f, (float) getHeight()));
    const juce::Rectangle<int> along (0, 0, getHeight(), getWidth());

    // RANDOM, a letter at a time: while rolling, each spins until it lands, R first, then
    // settles with a little bounce across the obi.
    const auto display = font (Face::Display, 58.0f);
    g.setFont (display);
    g.setColour (ink);
    const juce::String word ("RANDOM");
    auto x = 24.0f;
    for (int k = 0; k < word.length(); ++k)
    {
        const juce::String letter = juce::String::charToString (word[k]);
        const auto width = juce::GlyphArrangement::getStringWidth (display, letter);
        auto shown = letter;
        auto across = 0.0f;
        const auto lands = 110.0 + 62.0 * k;
        if (roll < lands)
        {
            shown = juce::String::charToString ((juce::juce_wchar) ('A' + ((int) (roll / 38.0) + k * 11) % 26));
            across = ((int) (roll / 38.0) + k) % 2 == 0 ? -5.0f : 5.0f;
        }
        else if (roll < lands + 140.0)
        {
            const auto t = (float) ((roll - lands) / 140.0);
            across = 9.0f * (1.0f - t) * (1.0f - t) * std::cos (t * juce::MathConstants<float>::pi * 1.5f);
        }
        g.drawText (shown, juce::Rectangle<float> (x, across, width + 8.0f, (float) along.getHeight()), juce::Justification::centredLeft, false);
        x += width;
    }

    // PRESS R, on an ink tag while the mouse is over.
    const auto label = labelFont();
    g.setFont (label);
    const auto tagWidth = juce::GlyphArrangement::getStringWidth (label, "PRESS R") + 10.0f;
    const auto tag = juce::Rectangle<float> ((float) along.getRight() - 24.0f - tagWidth + 5.0f, (float) along.getCentreY() - 9.0f, tagWidth, 18.0f);
    if (over && ! down)
    {
        g.setColour (obiInk);
        g.fillRect (tag);
    }
    g.setColour (over || down ? p.red : obiInk);
    g.drawText ("PRESS R", tag, juce::Justification::centred, false);
}

constexpr float chevronTile = 22.0f;

Chevrons::Chevrons() : Button ("Switch between dark and light")
{
    setTooltip ("Switch to the light theme");
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Chevrons::mouseEnter (const juce::MouseEvent& e)
{
    Button::mouseEnter (e);
    startTimerHz (60);
}

// Speeds up while the mouse is over, then coasts to a stop.
void Chevrons::timerCallback()
{
    const auto over = isMouseOver() || (crawlWhile && crawlWhile());
    const auto wanted = over ? 0.9f : 0.0f;
    speed += (wanted - speed) * 0.12f;
    offset = std::fmod (offset + speed, chevronTile);
    repaint();
    if (! over && speed < 0.01f)
    {
        speed = 0.0f;
        stopTimer();
    }
}

void Chevrons::paintButton (juce::Graphics& g, bool, bool)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.red);
    g.setColour (p.stripe);
    constexpr auto tile = chevronTile;
    const auto h = (float) getHeight();
    for (float x = -h - tile + offset; x < (float) getWidth() + tile; x += tile)
    {
        juce::Path stripe;
        stripe.addQuadrilateral (x, h, x + tile * 0.5f, h, x + tile * 0.5f + h, 0.0f, x + h, 0.0f);
        g.fillPath (stripe);
    }
}

//==============================================================================

void ChainMap::set (std::vector<Segment> newSegments, int newChainWidth, juce::Range<int> newVisible)
{
    const auto same = newChainWidth == chainWidth && newVisible == visible && newSegments.size() == segments.size()
                   && std::equal (newSegments.begin(), newSegments.end(), segments.begin(), [] (const Segment& a, const Segment& b)
                                  { return a.span == b.span && a.colour == b.colour; });
    if (same)
        return;
    segments = std::move (newSegments);
    chainWidth = newChainWidth;
    visible = newVisible;
    repaint();
}

void ChainMap::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto k = scale();
    const auto middle = (float) getHeight() * 0.5f;
    g.setColour (p.sunk);
    g.fillRect (juce::Rectangle<float> (0.0f, middle - 2.0f, (float) getWidth(), 4.0f));
    for (const auto& segment : segments)
    {
        g.setColour (segment.colour);
        g.fillRect (juce::Rectangle<float> ((float) segment.span.getStart() * k, middle - 2.0f, juce::jmax (2.0f, (float) segment.span.getLength() * k), 4.0f));
    }
    g.setColour (p.text);
    g.drawRect (juce::Rectangle<float> ((float) visible.getStart() * k + 0.75f, middle - 4.25f, (float) visible.getLength() * k - 1.5f, 8.5f), 1.5f);
}

void ChainMap::mouseDown (const juce::MouseEvent& e)
{
    const auto at = (int) ((float) e.x / scale());
    auto viewX = visible.getStart();
    if (! visible.contains (at))
    {
        // A block's segment brings that block into view; anywhere else centres there.
        viewX = at - visible.getLength() / 2;
        for (const auto& segment : segments)
            if (segment.span.contains (at))
                viewX = segment.span.getStart() - CableBand::gap - CableBand::lead;
        if (onScroll)
            onScroll (juce::jmax (0, viewX));
    }
    grabbedAt = juce::jmax (0, viewX) - at;
}

void ChainMap::mouseDrag (const juce::MouseEvent& e)
{
    if (onScroll)
        onScroll (juce::jmax (0, (int) ((float) e.x / scale()) + grabbedAt));
}

Panel::GlobalDial::GlobalDial (Processor& p, const juce::String& parameter, const juce::String& label)
    : dial (label), attachment (*p.parameters().getParameter (parameter), dial)
{
    auto* param = p.parameters().getParameter (parameter);
    dial.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    dial.valueText = [param] { return param->getCurrentValueAsText(); };
}

Panel::Panel (Processor& p)
    : processor (p), texture (makeGrain()),
      back (Icon::Back, "Previous sound (Left arrow)"),
      forward (Icon::Forward, "Next sound (Right arrow)"),
      star (Icon::Star, "Add to favourites (F)"),
      list (Icon::List, "Favourites"),
      reset (Icon::Reset, "Clear all (Left arrow undoes)"),
      gear (Icon::Gear, "Settings"),
      source ({ "Live", "Sample" }, "Source"),
      playSample (Icon::Play, "Play the sample"),
      capture ("Capture", "Record input as a sample"),
      load ("Load", "Load a sample file"),
      strip (p),
      reroll ("Reroll", "New settings, same blocks (E)"),
      reorder ("Reorder", "Same blocks, new order (O)"),
      chainLock (Icon::Unlocked, "Lock blocks from Random"),
      morphTime (p, id::morphTime, "Time"), keepHits (p, id::keepHits, "Transients"),
      mix (p, id::mix, "Mix"), output (p, id::output, "Output"),
      morph (morphNames, "Morph"),
      record ("Rec", "Record output as a take"),
      playTake (Icon::Play, "Play the take"), folder (Icon::Folder, "Where takes are saved"),
      wave (p), dragTile (wave), addTile (p), cables (p), addSourceTile (p), settingsPage (p)
{
    setLookAndFeel (&look);
    setWantsKeyboardFocus (true);

    obi.onClick = [this]
    {
        processor.roll();
        refresh();
        startRoll();
    };
    obi.onEnter = [this] { chevrons.crawl(); };
    chevrons.crawlWhile = [this] { return obi.isMouseOver(); };
    rollFrames.tick = [this] { rollFrame(); };
    chevrons.onClick = [this]
    {
        const auto light = ! processor.library.lightTheme();
        processor.library.setLightTheme (light);
        setLight (light);
    };
    back.onClick = [this] { processor.goBack(); };
    forward.onClick = [this] { processor.goForward(); };
    star.onClick = [this]
    {
        processor.library.toggleFavourite (shown);
        shownIsFavourite = processor.library.isFavourite (shown);
    };
    list.onClick = [this] { showFavourites(); };
    reset.onClick = [this] { processor.reset(); };
    gear.onClick = [this] { showSettings (! settingsPage.isVisible()); };
    settingsPage.onClose = [this] { showSettings (false); };

    source.setTooltip ("Live input or a sample");
    source.onPick = [this] (int picked)
    {
        if (picked == 1 && processor.sample() == nullptr)
            chooseSample();
        else
            processor.setUsesSample (picked == 1);
    };
    playSample.onClick = [this] { processor.setSamplePlaying (! processor.isSamplePlaying()); };
    capture.live = true;
    capture.onClick = [this] { processor.toggleCapture(); };
    load.onClick = [this] { chooseSample(); };

    morph.setTooltip ("Transition between sounds");
    morph.onPick = [this] (int picked)
    {
        auto* parameter = processor.parameters().getParameter (id::morph);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) picked));
    };
    keepHits.dial.setTooltip ("Let the dry attacks through");
    reroll.onClick = [this] { processor.reroll(); refresh(); };
    reorder.onClick = [this] { processor.reorder(); refresh(); };
    chainLock.onClick = [this] { processor.setChainLocked (! processor.locks().chain); refresh(); };
    mix.dial.setTooltip ("Dry/wet");
    output.dial.setTooltip ("Output level");

    record.live = true;
    record.onClick = [this] { processor.toggleRecording(); };
    playTake.onClick = [this]
    {
        if (processor.isTakePlaying())
            processor.stopTake();
        else
            processor.playTake (0.0);
    };
    folder.onClick = [this] { showTakesMenu(); };

    // No scrollbar: the chain map under the rack, and the mouse wheel over it.
    rack.setScrollBarsShown (false, false, false, true);
    rack.setSingleStepSizes (24, 24);
    rack.setViewedComponent (&rackHolder, false);
    rack.onScroll = [this] { refresh(); }; // so the modulation cables move with the blocks
    chainMap.onScroll = [this] (int x) { rack.setViewPosition (x, 0); };
    addChildComponent (chainMap);
    rackHolder.addAndMakeVisible (addTile);
    rackHolder.addAndMakeVisible (cables);
    addAndMakeVisible (rack);
    addAndMakeVisible (addSourceTile);
    addAndMakeVisible (duct);
    addChildComponent (settingsPage);
    addChildComponent (switchedOff);
    duct.onFollow = [this] (int envelope, int block) { processor.setEnvelopeInput (envelope, block < 0 ? dryInput : fromBlock (block)); };
    duct.onMenu = [this] (int envelope) { showFollowMenu (envelope); };
    duct.onDepth = [this] (int slot, Knob knob, Mover mover, float amount) { processor.setMover (slot, knob, mover, amount); };
    duct.onChange = [this] { refresh(); };
    mixChip.setTitle ("Mix movement");
    mixChip.onChange = [this] (Mover m, float amount) { processor.setMovement (Global::Mix, { m, amount }); };
    mixChip.onCreate = [this] (SourceKind kind) { return addSourceFor (processor, kind); };
    morphTimeChip.setTitle ("Morph time movement");
    morphTimeChip.setTooltip ("Morph time modulation");
    morphTimeChip.onChange = [this] (Mover m, float amount) { processor.setMovement (Global::MorphTime, { m, amount }); };
    morphTimeChip.onCreate = [this] (SourceKind kind) { return addSourceFor (processor, kind); };
    const auto globalChip = [this] (MoverChip& chip, Global which, const juce::String& title, const juce::String& tip)
    {
        chip.setTitle (title);
        if (tip.isNotEmpty())
            chip.setTooltip (tip);
        chip.onChange = [this, which] (Mover m, float amount) { processor.setMovement (which, { m, amount }); };
        chip.onCreate = [this] (SourceKind kind) { return addSourceFor (processor, kind); };
        addAndMakeVisible (chip);
    };
    globalChip (keepHitsChip, Global::KeepHits, "Transients modulation", {});
    for (auto* c : std::initializer_list<juce::Component*> {
             &obi, &chevrons, &back, &forward, &star, &list, &reset, &gear, &mixChip, &morphTimeChip, &source, &playSample, &capture, &load, &strip,
             &reroll, &reorder, &chainLock, &morphTime.dial, &keepHits.dial, &mix.dial, &output.dial, &morph,
             &record, &playTake, &folder, &wave, &dragTile })
        addAndMakeVisible (c);
    // LFOs and envelopes can be dropped on these, as on any block knob.
    morphTime.dial.chip = &morphTimeChip;
    keepHits.dial.chip = &keepHitsChip;
    mix.dial.chip = &mixChip;

    setSize (width, height);
    setLight (processor.library.lightTheme());
    refresh();
    startTimerHz (30);
}

Panel::~Panel() { setLookAndFeel (nullptr); }

void Panel::setLight (bool light)
{
    look.setPalette (light ? Palette::light() : Palette::dark());
    chevrons.setTooltip (light ? "Switch to the dark theme" : "Switch to the light theme");
    sendLookAndFeelChange();
    repaint();
}

void Panel::refresh()
{
    if (switchedOff.isVisible() != processor.isSwitchedOff())
    {
        switchedOff.setVisible (processor.isSwitchedOff());
        switchedOff.toFront (false);
        if (settingsPage.isVisible())
            settingsPage.toFront (false);
    }
    const auto patch = processor.shownPatch();
    const auto movers = processor.display().shownMovers();
    if (patch.number != shown.number)
        repaint (contentLeft, 0, 420, headHeight);
    if (! sameSound (patch, shown) || patch.number != shown.number)
    {
        shown = patch;
        shownIsFavourite = processor.library.isFavourite (shown);
    }
    rebuildPanes (patch);

    // The knobs moved by the source whose tile, outlet or plug is under the mouse are
    // ringed, and its cable is lit.
    auto hovered = forcedTargets;
    for (size_t i = 0; i < tiles.size(); ++i)
        if (tiles[i]->isHovered())
            hovered = (int) i;
    if (duct.hoveredSource() >= 0)
        hovered = duct.hoveredSource();
    // An LFO or envelope in the hand: its cable is lit, and over a knob it's drawn to there.
    const auto dragged = isDragAndDropActive() ? sourceFromDragDescription (getCurrentDragDescription()) : -1;
    if (dragged >= 0)
        hovered = dragged;
    lit = hovered >= 0 && hovered < patch.sourceCount ? moverOf (hovered) : Mover::None;

    for (auto& pane : panes)
    {
        pane->setLit (lit);
        pane->refresh (patch, movers);
    }
    addTile.refresh (patch);
    for (size_t i = 0; i < tiles.size(); ++i)
        tiles[i]->refresh (patch, movers, (int) i == pickedSource);
    if (pickedSource < (int) lfoPanes.size())
    {
        lfoPanes[(size_t) pickedSource]->setLit (lit);
        lfoPanes[(size_t) pickedSource]->refresh (patch, movers);
    }
    addSourceTile.refresh (patch);
    const auto names = moverChoices (patch);
    reroll.setEnabled (patch.count > 0);
    reorder.setEnabled (patch.count > 1);
    const auto chainLocked = processor.locks().chain;
    chainLock.setToggleState (chainLocked, juce::dontSendNotification);
    chainLock.setIcon (chainLocked ? Icon::Locked : Icon::Unlocked);
    chainLock.setTooltip (chainLocked ? "Unlock blocks from Random" : "Lock blocks from Random");
    showMovement (mix, mixChip, Global::Mix, movers, names);
    showMovement (morphTime, morphTimeChip, Global::MorphTime, movers, names);
    showMovement (keepHits, keepHitsChip, Global::KeepHits, movers, names);
    cables.refresh (patch);
    const auto viewX = rack.getViewPositionX();
    cables.setView ({ viewX, viewX + rack.getMaximumVisibleWidth() });
    cables.setDimmed (hovered >= 0 || duct.followPreview().first >= 0);
    updateDuct (patch, hovered, dragged); // after the band, so modulation breaks where audio cables cross
    std::vector<ChainMap::Segment> segments;
    for (const auto& pane : panes)
        segments.push_back ({ { pane->getX(), pane->getRight() }, look.palette().block[(size_t) pane->type()] });
    chainMap.set (std::move (segments), rackHolder.getWidth(), { viewX, viewX + rack.getMaximumVisibleWidth() });
    chainMap.setVisible (rackHolder.getWidth() > rack.getMaximumVisibleWidth());

    back.setEnabled (processor.canGoBack());
    forward.setEnabled (processor.canGoForward());
    star.setIcon (shownIsFavourite ? Icon::StarFilled : Icon::Star);
    star.setTooltip (shownIsFavourite ? "Remove from favourites (F)" : "Add to favourites (F)");

    source.setSelected (processor.usesSample() ? 1 : 0);
    playSample.setEnabled (processor.usesSample());
    playSample.setIcon (processor.isSamplePlaying() ? Icon::Stop : Icon::Play);
    playSample.setTooltip (! processor.usesSample() ? "Choose Sample first"
                           : processor.isSamplePlaying() ? "Stop the sample" : "Play the sample");
    const auto capturing = processor.capture().isRecording();
    capture.setToggleState (capturing, juce::dontSendNotification);
    capture.setButtonText (capturing ? "Stop " + juce::String (processor.capture().seconds(), 1) + " s" : "Capture");
    capture.setTooltip (capturing ? "Stop and use as sample" : "Record input as a sample");
    strip.repaint();

    morph.setSelected (juce::roundToInt (processor.parameters().getRawParameterValue (id::morph)->load()));
    morphTime.dial.setEnabled (processor.parameters().getRawParameterValue (id::morph)->load() > 0.5f);
    morphTime.dial.setAlpha (morphTime.dial.isEnabled() ? 1.0f : 0.45f);
    morphTimeChip.setAlpha (morphTime.dial.getAlpha());

    record.setToggleState (processor.take().isRecording(), juce::dontSendNotification);
    record.setButtonText (processor.take().isRecording() ? "Stop" : "Rec");
    playTake.setEnabled (processor.hasTake());
    playTake.setIcon (processor.isTakePlaying() ? Icon::Stop : Icon::Play);
    playTake.setTooltip (processor.isTakePlaying() ? "Stop the take" : "Play the take");
    record.setTooltip (processor.take().isRecording() ? "Stop recording" : "Record output as a take");
    dragTile.setEnabled (processor.hasTake());
    dragTile.repaint();
    wave.refresh();
    repaint (contentLeft, height - deckHeight, 200, deckHeight); // the clock
}

void Panel::startRoll()
{
    frozenRoll = -1.0;
    rollStarted = juce::Time::getMillisecondCounterHiRes();
    rollFrames.startTimerHz (60);
    rollFrame();
}

void Panel::showRollAt (double ms)
{
    rollFrames.stopTimer();
    frozenRoll = ms < rollLength ? ms : -1.0;
    rollStarted = frozenRoll >= 0.0 ? 0.0 : juce::Time::getMillisecondCounterHiRes() - rollLength;
    rollFrame();
    repaint();
}

void Panel::rollFrame()
{
    const auto since = frozenRoll >= 0.0 ? frozenRoll : juce::Time::getMillisecondCounterHiRes() - rollStarted;
    const auto done = since >= rollLength;
    const auto ease = [] (double t) { t = juce::jlimit (0.0, 1.0, t); return (float) (1.0 - std::pow (1.0 - t, 3.0)); };
    obi.setRoll (done ? 1.0e9 : since);
    strip.setSweep (done || since > 560.0 ? -1.0f : ease (since / 520.0));
    const auto grow = done ? 1.0f : ease ((since - 120.0) / 480.0);
    cables.setGrow (grow);
    duct.setGrow (grow);
    repaint (contentLeft + 120, 0, 200, headHeight);
    if (done)
    {
        rollFrames.stopTimer();
        rollStarted = -1.0;
    }
}

void Panel::showMovement (GlobalDial& global, MoverChip& chip, Global which, const Movers::Sources& movers,
                          const juce::StringArray& names)
{
    const auto m = processor.movement (which);
    const auto where = (float) global.dial.valueToProportionOfLength (global.dial.getValue());
    global.dial.setMotion (knobSpan (where, m.mover, m.amount, movers.unipolar[(size_t) m.mover]),
                           movedValue (where, m.mover, m.amount, movers), m.mover != Mover::None && m.amount > 0.0f);
    global.dial.setLit (lit != Mover::None && m.mover == lit && m.amount > 0.0f);
    chip.setNames (names);
    chip.set (m.mover, m.amount);
}

// New panes whenever a module or source is added, taken out or moved to where another
// kind was. Never while one is being dragged.
void Panel::rebuildPanes (const Patch& patch)
{
    if (lifted != nullptr)
        return;
    std::vector<int> chain, sources;
    std::vector<bool> folded;
    for (int i = 0; i < patch.count; ++i)
    {
        chain.push_back ((int) patch.module (i).type);
        folded.push_back (patch.module (i).folded);
    }
    const auto foldsChanged = folded != folds;
    folds = folded;
    for (int i = 0; i < patch.sourceCount; ++i)
        sources.push_back ((int) patch.source (i).kind);

    if (chain != chainShape)
    {
        chainShape = chain;
        panes.clear();
        screenOrder.clear();
        for (int i = 0; i < patch.count; ++i)
        {
            auto& pane = *panes.emplace_back (std::make_unique<BlockPane> (processor, i, patch.module (i).type));
            pane.onLift = [this] (BlockPane& lift, int x) { liftBlock (lift, x); };
            pane.onDrop = [this] { dropBlock(); };
            rackHolder.addAndMakeVisible (pane);
            screenOrder.push_back ((size_t) i);
        }
        layOutBlocks();
        cables.toFront (false); // the jacks sit over the gaps between the panes
        repaint(); // the empty chain's note comes and goes
    }
    else if (foldsChanged)
    {
        layOutBlocks();
    }
    if (sources != sourceShape)
    {
        // One added: show its settings. Otherwise keep the one picked, if it's still there.
        if (! sourceShape.empty() && sources.size() > sourceShape.size())
            pickedSource = (int) sources.size() - 1;
        pickedSource = juce::jlimit (0, juce::jmax (0, (int) sources.size() - 1), pickedSource);
        sourceShape = sources;
        tiles.clear();
        lfoPanes.clear();
        for (int i = 0; i < patch.sourceCount; ++i)
        {
            auto& tile = *tiles.emplace_back (std::make_unique<SourceTile> (processor, i, patch.source (i).kind));
            tile.onPick = [this] (int picked) { pickSource (picked); };
            addAndMakeVisible (tile);
            addChildComponent (*lfoPanes.emplace_back (std::make_unique<LfoPane> (processor, i, patch.source (i).kind)));
            // Later, not from inside the click: picking rebuilds the panes, this one included.
            lfoPanes.back()->onDuplicated = [safe = juce::Component::SafePointer<Panel> (this)] (int copy)
            {
                juce::MessageManager::callAsync ([safe, copy] { if (safe != nullptr) safe->pickSource (copy); });
            };
        }
        layOutSources();
        repaint();
    }
    duct.toFront (false); // the cables run over the blocks and tiles
    switchedOff.setVisible (processor.isSwitchedOff());
    switchedOff.toFront (false);
    if (settingsPage.isVisible())
        settingsPage.toFront (false);
}

//==============================================================================

void Panel::paint (juce::Graphics& g)
{
    const auto& p = look.palette();
    g.fillAll (p.ground);
    g.setTiledImageFill (texture, 0, 0, 1.0f);
    g.fillRect (getLocalBounds());

    // Head
    g.setColour (p.text);
    g.setFont (font (Face::Display, 18.0f));
    g.drawText ("RT-TOIL", contentLeft, 0, 120, headHeight, juce::Justification::centredLeft, false);
    g.setFont (font (Face::Display, 30.0f));
    {
        // While rolling, each digit spins like an odometer's and lands in turn.
        const auto number = catalogueNumber (shown.number);
        const auto display = font (Face::Display, 30.0f);
        const auto since = rollStarted < 0.0 ? 1.0e9 : frozenRoll >= 0.0 ? frozenRoll : juce::Time::getMillisecondCounterHiRes() - rollStarted;
        auto x = (float) contentLeft + 124.0f;
        const auto digits = number.length() - 4;
        for (int k = 0; k < number.length(); ++k)
        {
            const juce::String glyph = juce::String::charToString (number[k]);
            const auto w = juce::GlyphArrangement::getStringWidth (display, glyph);
            auto drawn = glyph;
            auto dy = 0.0f;
            const auto d = k - digits;
            if (d >= 0)
            {
                const auto lands = 150.0 + 75.0 * d;
                if (since < lands)
                {
                    drawn = juce::String ((int) (since / 30.0 + d * 3) % 10);
                    dy = -6.0f + (float) std::fmod (since / 30.0, 1.0) * 12.0f;
                }
                else if (since < lands + 120.0)
                    dy = -5.0f * (1.0f - (float) ((since - lands) / 120.0));
            }
            g.drawText (drawn, juce::Rectangle<float> (x, dy, w + 4.0f, (float) headHeight), juce::Justification::centredLeft, false);
            x += w;
        }
    }
    g.setColour (p.lineStrong);
    for (const auto x : { contentLeft - 1, contentLeft + contentWidth })
    {
        g.fillRect (x - 5, 6, 11, 1); // registration crosses, clear of the INPUT frame
        g.fillRect (x, 1, 1, 11);
    }

    const auto f = frames();
    drawRuleFrame (g, p, f.input, "INPUT");
    drawRail (g, p, f.modulation, "MODULATION", RailEdge::Bottom);
    drawRail (g, p, f.random, "RANDOM", RailEdge::Top);
    drawRail (g, p, f.morph, "MORPH", RailEdge::Top);
    drawRail (g, p, f.output, "OUTPUT", RailEdge::Top);


    // Deck
    const auto& take = processor.take();
    const juce::Rectangle<int> deck (obiWidth, height - deckHeight, width - obiWidth, deckHeight);
    g.setColour (p.raised);
    g.fillRect (deck);
    g.setColour (take.isRecording() || processor.isTakePlaying() ? p.red : p.lineStrong);
    g.fillRect (deck.withHeight (1));
    const auto seconds = take.isRecording() || ! processor.isTakePlaying() ? take.seconds() : processor.takePosition();
    g.setColour (p.text);
    g.setFont (font (Face::Display, 22.0f));
    g.drawText (juce::String::formatted ("%02d:%02d", (int) seconds / 60, (int) seconds % 60),
                contentLeft + 84, height - deckHeight, 96, deckHeight, juce::Justification::centredLeft, false);
}

void Panel::layOutBlocks()
{
    // Spans go by place on screen. A block being dragged has its jack where the pane is
    // now, and the cables show where it would land.
    // From the left: the dry input, then each block with a jack gap after it, OUT, and the
    // tile that adds a block.
    const auto first = panes.empty() ? 0 : CableBand::lead + CableBand::gap;
    int x = first, liftedTo = -1;
    std::vector<juce::Range<int>> spans;
    for (const auto i : screenOrder)
    {
        auto& pane = *panes[i];
        const auto w = BlockPane::widthFor (pane.type(), folds[i]);
        if (&pane == lifted)
        {
            liftedTo = (int) spans.size();
            spans.push_back ({ pane.getX(), pane.getRight() });
        }
        else
        {
            pane.setBounds (x, CableBand::height, w, BlockPane::height);
            spans.push_back ({ x, x + w });
        }
        x += w + CableBand::gap;
    }
    // A + in the gap before each block, level with the blocks' feet, where no cable runs.
    // Not while a block is dragged, nor when the chain is full.
    while (insertButtons.size() < panes.size())
    {
        const auto at = (int) insertButtons.size();
        auto button = std::make_unique<IconButton> (Icon::Plus, "Add block here");
        button->onClick = [this, at] { showAddBlockMenu (processor, *insertButtons[(size_t) at], at); };
        rackHolder.addAndMakeVisible (*button);
        insertButtons.push_back (std::move (button));
    }
    const auto showInserts = lifted == nullptr && panes.size() < (size_t) maxModules;
    for (size_t k = 0; k < insertButtons.size(); ++k)
    {
        auto& button = *insertButtons[k];
        button.setVisible (showInserts && k < spans.size());
        if (k < spans.size())
        {
            constexpr auto size = BlockPane::iconSize;
            const auto gapCentre = spans[k].getStart() - CableBand::gap / 2;
            const auto footCentre = CableBand::height + BlockPane::height - BlockPane::footHeight / 2;
            button.setBounds (gapCentre - size / 2, footCentre - size / 2, size, size);
            button.toFront (false);
        }
    }
    const auto addAt = panes.empty() ? 0 : x + CableBand::lead + gap;
    addTile.setBounds (addAt, CableBand::height, AddTile::width, BlockPane::height);
    rackHolder.setSize (juce::jmax (rack.getWidth(), addAt + AddTile::width), rackHeight);
    cables.setBounds (0, 0, rackHolder.getWidth(), rackHeight);
    cables.setLayout (std::move (spans), lifted != nullptr ? lifted->slot() : -1, liftedTo);

}

// The modulation cables, routed as the Duct describes: from each source's outlet on the
// MODULATION shelf's edge into a track of its own along the top of the duct, along to the
// gap beside each block it moves, down it, in along the channel above the knob's row, and
// onto a plug beside the knob. An envelope that follows a block has a cable back from that
// block's OUT jack. The tracks are put in the order that gives the fewest crossings.
void Panel::updateDuct (const Patch& shownPatch, int hovered, int dragged)
{
    const auto& p = paletteOf (*this);
    // While an envelope's IN is dragged over an OUT, its cable is drawn from there; while
    // an LFO or envelope is dragged over a knob, its cable is drawn to there.
    auto patch = shownPatch;
    if (dragged >= 0 && dragged < patch.sourceCount)
        for (const auto& pane : panes)
            if (const auto knob = pane->dropTarget(); knob.has_value() && pane->slot() < patch.count)
            {
                auto& m = patch.module (pane->slot());
                m.mover[(size_t) *knob] = moverOf (dragged);
                m.amount[(size_t) *knob] = m.amount[(size_t) *knob] > 0.0f ? m.amount[(size_t) *knob] : 0.5f;
            }
    const auto [previewSource, previewBlock] = duct.followPreview();
    if (previewSource >= 0 && previewSource < patch.sourceCount)
        patch.sources[(size_t) previewSource].envelope.input = previewBlock < 0 ? dryInput : fromBlock (previewBlock);
    const auto hoveredOut = cables.hoveredOut();

    const auto viewLeft = (float) rack.getX(), viewRight = (float) (rack.getX() + rack.getMaximumVisibleWidth());
    const auto inView = [&] (float x) { return x >= viewLeft && x <= viewRight; };
    const auto clampX = [&] (float x) { return juce::jlimit (viewLeft, viewRight, x); };
    const auto shift = (float) (rack.getX() - rack.getViewPositionX()); // rack to panel, across
    const auto edge = (float) blocksTop; // the shelf's edge: the outlets, and the duct's top wall
    const auto jackTop = (float) (blocksTop + CableBand::jackY - CableBand::jackSize / 2);
    const auto gapWidth = (float) CableBand::gap;

    // Where each cable comes down: a drop per source, gap and side. In a gap, the cables
    // turning left come first, shallow rows nearest their block, then those turning right,
    // deep rows furthest from theirs, so no turn-in crosses another cable's way down.
    struct Turn { const BlockPane* pane; BlockPane::Socket socket; float channel = 0.0f, tagX = 0.0f; };
    struct Drop { int source; float gapLeft; bool fromLeft; int deepest = 0; float x = 0.0f; std::vector<Turn> turns; };
    std::vector<Drop> drops;
    for (const auto& pane : panes)
    {
        const auto paneX = shift + (float) pane->getX();
        const auto cols = BlockPane::columnsFor (pane->type());
        for (const auto& socket : pane->sockets (patch))
        {
            const auto i = sourceOf (socket.mover);
            if (i < 0 || i >= patch.sourceCount)
                continue;
            const auto fromLeft = socket.column < 0 || cols == 1 || (float) socket.column < (float) cols * 0.5f;
            const auto gapLeft = fromLeft ? paneX - gapWidth : paneX + (float) pane->getWidth();
            const auto row = socket.column < 0 ? 3 : (socket.rowTop - BlockPane::barHeight - BlockPane::edge / 2) / BlockPane::cellHeight;
            auto it = std::find_if (drops.begin(), drops.end(), [&] (const Drop& d)
                                    { return d.source == i && d.fromLeft == fromLeft && std::abs (d.gapLeft - gapLeft) < 0.5f; });
            if (it == drops.end())
            {
                drops.push_back ({ i, gapLeft, fromLeft });
                it = drops.end() - 1;
            }
            it->deepest = juce::jmax (it->deepest, row);
            it->turns.push_back ({ pane.get(), socket });
        }
    }
    {
        std::vector<float> gaps;
        for (const auto& d : drops)
            if (std::none_of (gaps.begin(), gaps.end(), [&] (float g) { return std::abs (g - d.gapLeft) < 0.5f; }))
                gaps.push_back (d.gapLeft);
        for (const auto g : gaps)
        {
            std::vector<Drop*> turningLeft, turningRight;
            for (auto& d : drops)
                if (std::abs (d.gapLeft - g) < 0.5f)
                    (d.fromLeft ? turningRight : turningLeft).push_back (&d);
            std::sort (turningLeft.begin(), turningLeft.end(), [] (const Drop* a, const Drop* b)
                       { return a->deepest != b->deepest ? a->deepest < b->deepest : a->source < b->source; });
            std::sort (turningRight.begin(), turningRight.end(), [] (const Drop* a, const Drop* b)
                       { return a->deepest != b->deepest ? a->deepest > b->deepest : a->source < b->source; });
            turningLeft.insert (turningLeft.end(), turningRight.begin(), turningRight.end());
            const auto n = (float) turningLeft.size();
            const auto pitch = turningLeft.size() <= 3 ? 3.0f : 2.0f;
            for (size_t k = 0; k < turningLeft.size(); ++k)
                turningLeft[k]->x = g + gapWidth * 0.5f + ((float) k - (n - 1.0f) * 0.5f) * pitch;
        }
    }
    // Along the channel above the knob's row, a little lower for each cable already in it.
    std::map<std::tuple<const BlockPane*, int, bool>, int> inChannel;
    for (auto& d : drops)
    {
        std::sort (d.turns.begin(), d.turns.end(), [] (const Turn& a, const Turn& b) { return a.socket.rowTop < b.socket.rowTop; });
        for (auto& t : d.turns)
        {
            const auto origin = juce::Point<float> (shift + (float) t.pane->getX(), (float) (blocksTop + t.pane->getY()));
            const auto m = inChannel[{ t.pane, t.socket.rowTop, d.fromLeft }]++;
            const auto centre = origin + t.socket.centre.toFloat();
            const auto folded = t.socket.column < 0;
            t.channel = folded ? centre.y - 14.0f - 2.5f * (float) m : origin.y + (float) t.socket.rowTop + 1.5f + 2.5f * (float) m;
            t.tagX = folded ? centre.x : d.fromLeft ? centre.x - (float) t.socket.radius - 11.0f : centre.x + (float) t.socket.radius + 11.0f;
        }
    }

    // One track per cable: a source's cable to every drop, and each envelope's cable back.
    struct Item { bool envelope; int source; float up, lo, hi; std::vector<float> downs; int block = -1; float jackX = 0.0f; };
    std::vector<Item> items;
    const auto outletX = [&] (int i) { return (float) tiles[(size_t) i]->getRight() - 12.0f; };
    const auto socketX = [&] (int i) { return (float) tiles[(size_t) i]->getX() + 12.0f; };
    const auto outJackX = [&] (const BlockPane& pane) { return shift + (float) pane.getRight() + (float) CableBand::jackSize * 0.5f + 2.0f; };
    for (int i = 0; i < patch.sourceCount && i < (int) tiles.size(); ++i)
    {
        Item item { false, i, outletX (i), outletX (i), outletX (i), {} };
        for (const auto& d : drops)
            if (d.source == i)
            {
                item.lo = juce::jmin (item.lo, clampX (d.x));
                item.hi = juce::jmax (item.hi, clampX (d.x));
                if (inView (d.x))
                    item.downs.push_back (d.x);
            }
        if (item.lo < item.hi || ! item.downs.empty())
            items.push_back (item);
        const auto b = patch.source (i).kind == SourceKind::Envelope ? blockOf (patch.source (i).envelope.input) : -1;
        for (const auto& pane : panes)
            if (b >= 0 && pane->slot() == b)
            {
                Item follow { true, i, socketX (i), 0.0f, 0.0f, {}, b, outJackX (*pane) };
                follow.lo = juce::jmin (follow.up, clampX (follow.jackX));
                follow.hi = juce::jmax (follow.up, clampX (follow.jackX));
                if (inView (follow.jackX))
                    follow.downs.push_back (follow.jackX);
                items.push_back (follow);
            }
    }
    {
        // A crossing: one item's way up passing a lower track's run, or a way down passing a
        // higher one. Every order is tried while there are few enough cables; the last answer
        // is kept while the cables stay where they are.
        juce::String key;
        for (const auto& item : items)
        {
            key << (item.envelope ? "e" : "m") << item.source << ':' << juce::roundToInt (item.up) << ',' << juce::roundToInt (item.lo) << ',' << juce::roundToInt (item.hi);
            for (const auto x : item.downs)
                key << ',' << juce::roundToInt (x);
            key << ';';
        }
        if (key != trackKey || trackOrder.size() != items.size())
        {
            trackKey = key;
            std::vector<int> order (items.size());
            std::iota (order.begin(), order.end(), 0);
            std::sort (order.begin(), order.end(), [&] (int a, int b) { return items[(size_t) a].up < items[(size_t) b].up; });
            const auto cost = [&] (const std::vector<int>& o)
            {
                int c = 0;
                for (size_t ye = 0; ye < o.size(); ++ye)
                    for (size_t yg = 0; yg < o.size(); ++yg)
                    {
                        if (ye == yg)
                            continue;
                        const auto& e = items[(size_t) o[ye]];
                        const auto& g = items[(size_t) o[yg]];
                        if (yg < ye && g.lo < e.up && e.up < g.hi)
                            ++c;
                        if (yg > ye)
                            for (const auto d : e.downs)
                                c += g.lo < d && d < g.hi ? 1 : 0;
                    }
                return c;
            };
            auto best = order;
            if (order.size() <= 7)
            {
                auto bestCost = cost (order);
                auto tryOrder = order;
                std::sort (tryOrder.begin(), tryOrder.end());
                do
                {
                    const auto c = cost (tryOrder);
                    if (c < bestCost)
                    {
                        bestCost = c;
                        best = tryOrder;
                    }
                } while (bestCost > 0 && std::next_permutation (tryOrder.begin(), tryOrder.end()));
            }
            trackOrder = best;
        }
    }
    const auto pitch = items.size() <= 5 ? 4.0f : 16.0f / (float) (items.size() - 1);
    std::vector<float> trackY (items.size());
    for (size_t k = 0; k < trackOrder.size(); ++k)
        trackY[(size_t) trackOrder[k]] = edge + 9.0f + pitch * (float) k;

    std::vector<Duct::Run> runs;
    std::vector<Duct::Plug> plugs;
    for (size_t n = 0; n < items.size(); ++n)
    {
        const auto& item = items[n];
        const auto i = item.source;
        const auto y = trackY[n];
        Duct::Run run;
        run.lit = i == hovered;
        if (! item.envelope)
        {
            run.colour = p.cyan;
            run.group = i;
            const std::vector<juce::Point<float>> head { { item.up, edge }, { item.up, y } };
            for (const auto& d : drops)
            {
                if (d.source != i)
                    continue;
                if (! inView (d.x))
                {
                    // Scrolled away: the track runs to the edge and says so.
                    const auto right = d.x > viewRight;
                    auto line = head;
                    line.push_back ({ right ? viewRight : viewLeft, y });
                    run.lines.push_back (line);
                    run.arrows.push_back ({ { right ? viewRight - 1.0f : viewLeft + 1.0f, y }, right });
                    continue;
                }
                // L1, L2 for LFOs and E, E1, E2 for envelopes, as their tiles are named.
                const auto tag = sourceName (patch, i).startsWith ("LFO") ? "L" + sourceName (patch, i).fromLastOccurrenceOf (" ", false, false)
                               : "E" + sourceName (patch, i).fromFirstOccurrenceOf (" ", false, false);
                for (const auto& t : d.turns)
                {
                    const auto centreY = (float) (blocksTop + t.pane->getY()) + (float) t.socket.centre.y;
                    auto line = head;
                    line.insert (line.end(), { { d.x, y }, { d.x, t.channel }, { t.tagX, t.channel }, { t.tagX, centreY - 5.0f } });
                    run.lines.push_back (line);
                    Duct::Plug plug;
                    plug.slot = t.pane->slot();
                    plug.knob = t.socket.knob;
                    plug.mover = t.socket.mover;
                    plug.amount = t.socket.amount;
                    plug.source = i;
                    plug.box = juce::Rectangle<float> (13.0f, 10.0f).withCentre ({ t.tagX, centreY });
                    plug.name = sourceName (patch, i);
                    plug.tag = tag;
                    plugs.push_back (plug);
                }
            }
        }
        else
        {
            const auto colour = p.block[(size_t) patch.module (item.block).type];
            run.colour = colour;
            run.group = 100 + i;
            run.lit = run.lit || hoveredOut == item.block || previewSource == i;
            if (inView (item.jackX))
                run.lines.push_back ({ { item.jackX, jackTop }, { item.jackX, y }, { item.up, y }, { item.up, edge } });
            else
            {
                const auto right = item.jackX > viewRight;
                run.lines.push_back ({ { right ? viewRight : viewLeft, y }, { item.up, y }, { item.up, edge } });
                run.arrows.push_back ({ { right ? viewRight - 1.0f : viewLeft + 1.0f, y }, right });
            }
        }
        for (const auto& line : run.lines)
            run.path.addPath (cablePath (line));
        runs.push_back (std::move (run));
    }

    // Breaks: a way down passing a sound cable's run, or another cable's track or channel.
    const auto audioAt = [&] (float x)
    {
        auto ys = cables.crossings (x - (float) rack.getX() + (float) rack.getViewPositionX());
        for (auto& y : ys)
            y += (float) blocksTop;
        return ys;
    };
    for (auto& run : runs)
        for (const auto& line : run.lines)
            for (size_t k = 1; k < line.size(); ++k)
            {
                const auto a = line[k - 1], b = line[k];
                if (std::abs (a.x - b.x) > 0.01f)
                    continue;
                const auto low = juce::jmin (a.y, b.y) + 1.0f, high = juce::jmax (a.y, b.y) - 1.0f;
                const auto add = [&] (float y)
                {
                    if (y > low && y < high && std::none_of (run.gaps.begin(), run.gaps.end(), [&] (juce::Point<float> g) { return g.x == a.x && std::abs (g.y - y) < 0.5f; }))
                        run.gaps.push_back ({ a.x, y });
                };
                for (const auto y : audioAt (a.x))
                    add (y);
                for (const auto& other : runs)
                    if (other.group != run.group)
                        for (const auto& otherLine : other.lines)
                            for (size_t j = 1; j < otherLine.size(); ++j)
                            {
                                const auto c = otherLine[j - 1], d = otherLine[j];
                                if (std::abs (c.y - d.y) < 0.01f && a.x > juce::jmin (c.x, d.x) + 1.0f && a.x < juce::jmax (c.x, d.x) - 1.0f)
                                    add (c.y);
                            }
            }

    // Checked, not drawn: a turn-in (along a channel) never crosses another cable's way down.
    turnCrossings = 0;
    for (const auto& run : runs)
        for (const auto& line : run.lines)
            if (line.size() == 6)
            {
                const auto y = line[3].y, x1 = juce::jmin (line[3].x, line[4].x), x2 = juce::jmax (line[3].x, line[4].x);
                for (const auto& other : runs)
                    if (other.group != run.group)
                        for (const auto& down : other.lines)
                            if (down.size() == 6 && down[2].x > x1 + 0.5f && down[2].x < x2 - 0.5f && y > down[2].y && y < down[3].y)
                                ++turnCrossings;
            }

    // The outlets and IN sockets on the shelf's edge, and the OUTs an IN could follow.
    std::vector<Duct::Outlet> outlets;
    std::vector<Duct::Socket> sockets;
    for (int i = 0; i < patch.sourceCount && i < (int) tiles.size(); ++i)
    {
        Duct::Outlet outlet;
        outlet.source = i;
        outlet.box = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ outletX (i), edge });
        outlet.patched = std::any_of (drops.begin(), drops.end(), [i] (const Drop& d) { return d.source == i; });
        outlet.on = patch.source (i).isOn();
        outlet.name = sourceName (patch, i);
        outlets.push_back (outlet);
        if (patch.source (i).kind != SourceKind::Envelope)
            continue;
        Duct::Socket socket;
        socket.source = i;
        socket.box = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ socketX (i), edge });
        socket.colour = juce::Colours::transparentBlack;
        socket.tip = sourceName (patch, i) + " follows Input";
        const auto b = blockOf (shownPatch.source (i).envelope.input);
        if (b >= 0 && b < shownPatch.count)
        {
            socket.colour = p.block[(size_t) shownPatch.module (b).type];
            socket.tip = sourceName (patch, i) + " follows " + moduleName (shownPatch, b);
        }
        sockets.push_back (socket);
    }
    std::vector<Duct::Jack> jacks;
    jacks.push_back ({ -1, juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ shift + (float) CableBand::lead * 0.5f, (float) (blocksTop + CableBand::jackY) }), {} });
    for (const auto& pane : panes)
        jacks.push_back ({ pane->slot(), juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ outJackX (*pane), (float) (blocksTop + CableBand::jackY) }),
                          pane->getBounds().translated (rack.getX() - rack.getViewPositionX(), blocksTop) });

    const juce::Rectangle<int> rackView (rack.getX(), rack.getY(), rack.getMaximumVisibleWidth(), rackHeight);
    duct.set (rackView, std::move (runs), std::move (plugs), std::move (outlets), std::move (sockets), std::move (jacks), cables.anyLit());
}

void Panel::showFollowMenu (int envelope)
{
    const auto patch = processor.shownPatch();
    if (envelope >= patch.sourceCount)
        return;
    const auto current = patch.source (envelope).envelope.input;
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addSectionHeader (sourceName (patch, envelope).toUpperCase() + " FOLLOWS");
    menu.addItem (1, "Input", true, current == dryInput);
    for (int b = 0; b < patch.count; ++b)
        menu.addItem (2 + b, moduleName (patch, b), true, current == fromBlock (b));
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(),
                        [safe = juce::Component::SafePointer<Panel> (this), envelope] (int picked)
    {
        if (safe != nullptr && picked > 0)
            safe->processor.setEnvelopeInput (envelope, picked == 1 ? dryInput : fromBlock (picked - 2));
    });
}

// The tiles from the left, then the +, and the picked one's settings at the right.
void Panel::layOutSources()
{
    const auto area = inside (frames().modulation, modHeight - 16);
    auto x = area.getX();
    for (auto& tile : tiles)
    {
        tile->setBounds (x, area.getY(), SourceTile::width, area.getHeight());
        x += SourceTile::width + 4;
    }
    addSourceTile.setBounds (x, area.getY(), AddSourceTile::width, area.getHeight());
    for (size_t i = 0; i < lfoPanes.size(); ++i)
    {
        lfoPanes[i]->setBounds (area.getRight() - LfoPane::width, area.getY(), LfoPane::width, area.getHeight());
        lfoPanes[i]->setVisible ((int) i == pickedSource);
    }
}

void Panel::pickSource (int index)
{
    pickedSource = index;
    layOutSources();
    refresh();
}

void Panel::showTargetsOf (int index)
{
    forcedTargets = index;
    refresh();
}

void SwitchedOff::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.ground.withAlpha (0.72f));
    g.setColour (p.text);
    g.setFont (font (Face::Display, 30.0f));
    g.drawText ("BYPASSED", getLocalBounds(), juce::Justification::centred, false);
}

void Panel::showSettings (bool show)
{
    gear.setToggleState (show, juce::dontSendNotification);
    gear.setTooltip (show ? "Close settings (Esc)" : "Settings");
    duct.setVisible (! show); // the cables are drawn over everything, so they go while it's open
    if (show)
        settingsPage.show(); // over everything, the cables too
    else
    {
        settingsPage.setVisible (false);
        grabKeyboardFocus();
    }
}

void Panel::scrollRackTo (int x)
{
    rack.setViewPosition (x, 0);
    refresh();
}

void Panel::dragBlockTo (int slot, int x)
{
    refresh();
    if (slot < 0 || slot >= (int) panes.size())
        return;
    liftBlock (*panes[(size_t) slot], x);
    dropBlock();
    refresh();
}

void Panel::liftBlock (BlockPane& pane, int x)
{
    lifted = &pane;
    pane.toFront (false);
    const auto w = pane.getWidth();
    pane.setTopLeftPosition (juce::jlimit (0, rackHolder.getWidth() - w, x), CableBand::height);

    // The others make room as it passes over them. It swaps with a neighbour once its
    // leading edge crosses that neighbour's middle, as drawn: the right edge going right,
    // the left edge going left. So a wide block moves as soon as it covers half of a
    // narrow one, whatever its own width. After a swap the neighbour's middle is behind
    // that edge, so it doesn't flick back.
    std::vector<size_t> others;
    for (const auto i : screenOrder)
        if (panes[i].get() != &pane)
            others.push_back (i);
    const auto middle = [&] (size_t k) { return panes[others[k]]->getBounds().getCentreX(); };
    const auto was = (size_t) (std::find (screenOrder.begin(), screenOrder.end(), (size_t) pane.slot()) - screenOrder.begin());
    auto at = was;
    while (at > 0 && pane.getX() < middle (at - 1))
        --at;
    if (at == was) // not going left, so maybe right; a wide block's far edge is past both
        while (at < others.size() && pane.getRight() > middle (at))
            ++at;
    others.insert (others.begin() + (std::ptrdiff_t) at, (size_t) pane.slot());
    screenOrder = others;
    layOutBlocks();

    // Near either end, the rack scrolls along.
    const auto inView = rack.getLocalPoint (&rackHolder, pane.getBounds().getCentre());
    rack.autoScroll (inView.x < w / 2 ? 0 : inView.x > rack.getWidth() - w / 2 ? rack.getWidth() : inView.x, inView.y, 20, 12);
}

void Panel::dropBlock()
{
    if (lifted == nullptr)
        return;
    const auto from = lifted->slot();
    const auto to = (int) (std::find (screenOrder.begin(), screenOrder.end(), (size_t) from) - screenOrder.begin());
    lifted = nullptr;
    for (size_t i = 0; i < screenOrder.size(); ++i)
        screenOrder[i] = i; // panes stay with their slots, and the slots change places
    layOutBlocks();
    processor.moveModule (from, to);
    chainShape.clear(); // rebuilt with the new order on the next refresh
    repaint();
}

void Panel::resized()
{
    duct.setBounds (getLocalBounds());
    settingsPage.setBounds (contentLeft, headHeight, contentWidth, height - deckHeight - headHeight);
    switchedOff.setBounds (contentLeft, headHeight, contentWidth, height - deckHeight - headHeight);
    obi.setBounds (0, 0, obiWidth, height - chevronHeight);
    chevrons.setBounds (0, height - chevronHeight, obiWidth, chevronHeight);

    const auto f = frames();
    constexpr auto buttonTop = (headHeight - buttonSize) / 2;
    auto x = contentLeft + 326;
    for (auto* button : { &back, &forward, &star, &list, &reset, &gear })
    {
        button->setBounds (x, buttonTop, buttonSize, buttonSize);
        x += buttonSize + 6;
    }

    auto input = insideRule (f.input);
    source.setBounds (input.removeFromLeft (152));
    input.removeFromLeft (6);
    playSample.setBounds (input.removeFromLeft (buttonSize));
    input.removeFromLeft (6);
    capture.setBounds (input.removeFromLeft (100));
    input.removeFromLeft (6);
    load.setBounds (input);
    strip.setBounds (contentLeft, headHeight, contentWidth, stripHeight);

    rack.setBounds (rackLeft, blocksTop, rackWidth, rackHeight);
    chainMap.setBounds (rackLeft, mapTop, rackWidth, mapHeight);
    layOutBlocks();
    layOutSources();

    // A dial with what moves it underneath.
    const auto moved = [] (Dial& d, MoverChip* chip, juce::Rectangle<int> cell)
    {
        d.setBounds (cell.removeFromTop (dialHeight));
        if (chip != nullptr)
            chip->setBounds (cell.removeFromTop (chipHeight));
    };
    // Each dial, with its name, centred on the shelf; what moves it, shown only when
    // something does, hangs underneath. Buttons and segments are centred on the shelf too.
    const auto centred = [] (juce::Rectangle<int> shelf, int high)
    {
        auto r = inside (shelf, dialHeight);
        return r.withY (r.getCentreY() - high / 2).withHeight (high);
    };
    constexpr auto controlsHigh = dialHeight + chipHeight;
    auto morphArea = inside (f.morph, dialHeight).withHeight (controlsHigh);
    auto random = centred (f.random, buttonSize);
    reroll.setBounds (random.removeFromLeft (cellWidth));
    random.removeFromLeft (6);
    reorder.setBounds (random.removeFromLeft (cellWidth));
    random.removeFromLeft (6);
    chainLock.setBounds (random.removeFromLeft (buttonSize));
    moved (morphTime.dial, &morphTimeChip, morphArea.removeFromRight (cellWidth));
    morphArea.removeFromRight (12);
    morph.setBounds (centred (f.morph, buttonSize).withX (morphArea.getX()).withWidth (morphArea.getWidth()));

    auto out = inside (f.output, dialHeight).withHeight (controlsHigh);
    const auto next = [&out]
    {
        auto cell = out.removeFromLeft (cellWidth);
        out.removeFromLeft (cellGap);
        return cell;
    };
    moved (keepHits.dial, &keepHitsChip, next());
    moved (mix.dial, &mixChip, next());
    moved (output.dial, nullptr, next());

    const auto deckTop = height - deckHeight, deckButtonTop = deckTop + (deckHeight - buttonSize) / 2;
    record.setBounds (contentLeft, deckButtonTop, 72, buttonSize);
    wave.setBounds (contentLeft + 184, deckTop + 10, contentWidth - 184 - 224, deckHeight - 20);
    const auto right = contentLeft + contentWidth;
    playTake.setBounds (right - 212, deckButtonTop, buttonSize, buttonSize);
    dragTile.setBounds (right - 172, deckButtonTop, 128, buttonSize);
    folder.setBounds (right - buttonSize, deckButtonTop, buttonSize, buttonSize);
}

bool Panel::keyPressed (const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown() || key.getModifiers().isAltDown())
        return false; // leave the host's shortcuts alone
    const auto letter = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    if (letter == 'r')
        obi.onClick();
    else if (letter == 'e' && reroll.isEnabled())
        reroll.onClick();
    else if (letter == 'o' && reorder.isEnabled())
        reorder.onClick();
    else if (letter == 'f')
        star.onClick();
    else if (key.isKeyCode (juce::KeyPress::leftKey))
        processor.goBack();
    else if (key.isKeyCode (juce::KeyPress::rightKey))
        processor.goForward();
    else
        return false;
    return true;
}

//==============================================================================

void Panel::showFavourites()
{
    const auto favourites = processor.library.favourites();
    juce::PopupMenu menu;
    menu.setLookAndFeel (&look);
    menu.addSectionHeader ("FAVOURITES");
    if (favourites.empty())
    {
        menu.addItem (-1, "None yet", false);
        menu.addItem (-2, "Press the star (F) to keep the sound you're hearing", false);
    }
    for (size_t i = 0; i < favourites.size(); ++i)
        menu.addItem ((int) i + 1, describe (favourites[i]));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (list), [safe = juce::Component::SafePointer<Panel> (this), favourites] (int picked)
    {
        if (safe != nullptr && picked > 0 && picked <= (int) favourites.size())
            safe->processor.recall (favourites[(size_t) picked - 1]);
    });
}

void Panel::chooseSample()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File {}, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult().existsAsFile())
            processor.loadSample (c.getResult(), true);
    });
}

void Panel::showTakesMenu()
{
    const auto where = processor.library.takesFolder();
    juce::PopupMenu menu;
    menu.setLookAndFeel (&look);
    menu.addSectionHeader ("TAKES ARE SAVED IN");
    menu.addItem (-1, where.getFullPathName(), false);
    menu.addSeparator();
    menu.addItem (1, "Open in Explorer");
    menu.addItem (2, "Change folder...");
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (folder), [safe = juce::Component::SafePointer<Panel> (this), where] (int picked)
    {
        if (safe == nullptr)
            return;
        if (picked == 1)
            where.startAsProcess();
        if (picked != 2)
            return;
        safe->chooser = std::make_unique<juce::FileChooser> ("Choose a folder for takes", where);
        safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [safe] (const juce::FileChooser& c)
        {
            if (safe != nullptr && c.getResult().isDirectory())
                safe->processor.library.setTakesFolder (c.getResult());
        });
    });
}

bool Panel::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg");
}

void Panel::filesDropped (const juce::StringArray& files, int, int)
{
    strip.setDropping (false);
    processor.loadSample (juce::File (files[0]), true);
}

//==============================================================================

Editor::Editor (Processor& p) : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.sendLookAndFeelChange();
    setResizable (true, true);
    setResizeLimits (Panel::width * 2 / 3, Panel::height * 2 / 3, Panel::width * 2, Panel::height * 2);
    getConstrainer()->setFixedAspectRatio ((double) Panel::width / Panel::height);
    setSize (Panel::width, Panel::height);
}

void Editor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) Panel::width));
}

} // namespace toil
