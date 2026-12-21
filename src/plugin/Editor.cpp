#include "Editor.h"

namespace toil
{

namespace
{
constexpr int obiWidth = 92, chevronHeight = 72, pad = 16, gap = 8;
constexpr int buttonSize = 28; // every button in the head and the deck
constexpr int headHeight = 56, stripHeight = 100;
constexpr int blocksTop = headHeight + stripHeight + gap;
constexpr int rackHeight = CableBand::height + BlockPane::height; // the cables run along the top
constexpr int panesTop = blocksTop + CableBand::height;
constexpr int scrollBar = 6;
constexpr int modTop = blocksTop + rackHeight + scrollBar + 2 + gap, modHeight = 136;
constexpr int trayTop = modTop + modHeight; // the cable tray, under the MODULATION strip
constexpr int globalsTop = trayTop + Duct::height, globalsHeight = 114;
constexpr int deckHeight = 64;
constexpr int frameBar = frameBarHeight; // a frame's title bar, as a block's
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
    constexpr int randomWidth = 8 + 2 * cellWidth + 6 + 6 + buttonSize + 8;
    constexpr int outputWidth = 8 + 3 * cellWidth + 2 * cellGap + 8;
    f.random = { contentLeft, globalsTop, randomWidth, globalsHeight };
    f.output = { contentLeft + contentWidth - outputWidth, globalsTop, outputWidth, globalsHeight };
    f.morph = { f.random.getRight() + gap, globalsTop, f.output.getX() - gap - f.random.getRight() - gap, globalsHeight };
    return f;
}

// Where a frame's controls go: below its title, inside its rules.
juce::Rectangle<int> inside (juce::Rectangle<int> frame)
{
    return frame.withTrimmedTop (frameBar + 4).withTrimmedBottom (4).reduced (8, 0);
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

void Obi::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& p = paletteOf (*this);
    g.fillAll (down ? p.text : p.red);
    const auto ink = down ? p.ground : obiInk;
    g.setColour (ink);
    if (over && ! down)
        g.drawRect (getLocalBounds().reduced (6), 2);

    const juce::Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi).translated (0.0f, (float) getHeight()));
    const juce::Rectangle<int> along (0, 0, getHeight(), getWidth());
    g.setFont (font (Face::Display, 58.0f));
    g.drawText ("RANDOM", along.withTrimmedLeft (24), juce::Justification::centredLeft, false);
    g.setFont (labelFont());
    g.drawText ("PRESS R", along.withTrimmedRight (24), juce::Justification::centredRight, false);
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
    const auto wanted = isMouseOver() ? 0.9f : 0.0f;
    speed += (wanted - speed) * 0.12f;
    offset = std::fmod (offset + speed, chevronTile);
    repaint();
    if (! isMouseOver() && speed < 0.01f)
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

    obi.onClick = [this] { processor.roll(); refresh(); };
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

    rack.setScrollBarsShown (false, true);
    rack.setScrollBarThickness (scrollBar);
    rack.setSingleStepSizes (24, 24);
    rack.setViewedComponent (&rackHolder, false);
    rack.onScroll = [this] { refresh(); }; // so the modulation cables move with the blocks
    rackHolder.addAndMakeVisible (addTile);
    rackHolder.addAndMakeVisible (cables);
    addAndMakeVisible (rack);
    addAndMakeVisible (addSourceTile);
    addAndMakeVisible (duct);
    addChildComponent (settingsPage);
    addChildComponent (switchedOff);
    duct.blockAt = [this] (juce::Point<int> at, juce::Rectangle<int>& outline)
    {
        const auto view = rack.getBounds().withHeight (rackHeight);
        for (const auto& pane : panes)
        {
            const auto r = pane->getBounds().translated (rack.getX() - rack.getViewPositionX(), rack.getY()).getIntersection (view);
            if (r.contains (at))
            {
                outline = r;
                return pane->slot();
            }
        }
        return -1;
    };
    duct.onFollow = [this] (int envelope, int block) { processor.setEnvelopeInput (envelope, block < 0 ? dryInput : fromBlock (block)); };
    duct.onMenu = [this] (int envelope) { showFollowMenu (envelope); };
    duct.onDepth = [this] (int slot, Knob knob, Mover mover, float amount) { processor.setMover (slot, knob, mover, amount); };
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

    // The knobs moved by the source whose tile is under the mouse are ringed.
    auto hovered = forcedTargets;
    for (size_t i = 0; i < tiles.size(); ++i)
        if (tiles[i]->isHovered())
            hovered = (int) i;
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
    updateDuct (patch, hovered); // after the band, so modulation breaks where audio cables cross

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
    g.drawText (catalogueNumber (shown.number), contentLeft + 124, 0, 190, headHeight, juce::Justification::centredLeft, false);
    g.setColour (p.lineStrong);
    for (const auto x : { contentLeft - 1, contentLeft + contentWidth })
    {
        g.fillRect (x - 5, 6, 11, 1); // registration crosses, clear of the INPUT frame
        g.fillRect (x, 1, 1, 11);
    }

    const auto f = frames();
    drawRuleFrame (g, p, f.input, "INPUT");
    drawFrame (g, p, f.modulation, "MODULATION");
    drawFrame (g, p, f.random, "RANDOM");
    drawFrame (g, p, f.morph, "MORPH");
    drawFrame (g, p, f.output, "OUTPUT");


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

// The modulation cables take the same way as the audio ones. Each source has a lane: out
// of the bottom of its tile into the tray under the MODULATION strip, left to the margin
// beside the RANDOM bar, up it, and right along the top of the band over the blocks,
// above the audio cables. It comes down in the gap left of each block it moves (between
// that gap's OUT and IN jacks), turns in above its knob's row and drops into a plug beside
// the knob. Lanes nest at every corner: lane 0 is innermost. Where a cable has to pass
// an audio cable, or another source's lane, it breaks and the other runs over it.
void Panel::updateDuct (const Patch& patch, int hovered)
{
    const auto& p = paletteOf (*this);
    const juce::Rectangle<int> tray (obiWidth, trayTop, contentLeft + contentWidth - obiWidth, Duct::height);
    const auto viewLeft = (float) rack.getX(), viewRight = (float) (rack.getX() + rack.getMaximumVisibleWidth());
    const auto inView = [&] (float x) { return x >= viewLeft && x <= viewRight; };
    const auto paneOrigin = [&] (const BlockPane& pane)
    {
        return juce::Point<float> ((float) (rack.getX() - rack.getViewPositionX() + pane.getX()), (float) (rack.getY() + pane.getY()));
    };
    const auto outer = [] (int i) { return (float) (maxSources - 1 - i); };
    const auto trayY = [&] (int i) { return (float) trayTop + 3.0f + 2.0f * (float) i; };                // lane 0 top
    const auto trunkX = [&] (int i) { return (float) obiWidth + 2.0f + 1.5f * outer (i); };             // lane 0 right
    const auto bandY = [&] (int i) { return (float) blocksTop + 2.0f + 2.0f * outer (i); };             // lane 0 lowest
    const auto audioAt = [&] (float x)
    {
        auto ys = cables.crossings (x - (float) rack.getX() + (float) rack.getViewPositionX());
        for (auto& y : ys)
            y += (float) blocksTop;
        return ys;
    };

    // Where each source comes down, block by block: deeper rows further left in the gap,
    // so no cable's turn-in crosses another's way down.
    struct Target { const BlockPane* pane; std::vector<BlockPane::Socket> sockets; float deepest = 0.0f; float x = 0.0f; };
    std::vector<std::vector<Target>> targets ((size_t) patch.sourceCount);
    for (const auto& pane : panes)
    {
        std::vector<std::pair<int, Target>> entering;
        for (const auto& socket : pane->sockets (patch))
        {
            const auto i = sourceOf (socket.mover);
            if (i < 0 || i >= patch.sourceCount)
                continue;
            auto it = std::find_if (entering.begin(), entering.end(), [i] (const auto& e) { return e.first == i; });
            if (it == entering.end())
            {
                entering.push_back ({ i, Target { pane.get(), {}, 0.0f, 0.0f } });
                it = entering.end() - 1;
            }
            it->second.sockets.push_back (socket);
            it->second.deepest = juce::jmax (it->second.deepest, (float) socket.rowTop);
        }
        std::sort (entering.begin(), entering.end(), [] (const auto& a, const auto& b) { return a.second.deepest > b.second.deepest; });
        const auto gutterLeft = paneOrigin (*pane).x - (float) CableBand::gap;
        for (size_t k = 0; k < entering.size(); ++k)
        {
            entering[k].second.x = gutterLeft + 13.5f + 1.5f * (float) (k % 5);
            targets[(size_t) entering[k].first].push_back (entering[k].second);
        }
    }
    std::vector<float> farthest ((size_t) patch.sourceCount, -1.0f);
    for (int i = 0; i < patch.sourceCount; ++i)
        for (const auto& t : targets[(size_t) i])
            farthest[(size_t) i] = juce::jmax (farthest[(size_t) i], juce::jlimit (viewLeft, viewRight, t.x));

    std::vector<Duct::Run> runs;
    std::vector<Duct::Plug> plugs;
    std::vector<Duct::Socket> sockets;
    for (int i = 0; i < patch.sourceCount && i < (int) tiles.size(); ++i)
    {
        const auto& tile = *tiles[(size_t) i];
        const auto tileBottom = (float) tile.getBottom() + 3.0f;
        const auto lane = bandY (i);

        Duct::Run run;
        run.colour = p.cyan;
        run.lit = i == hovered;
        for (const auto& t : targets[(size_t) i])
        {
            const auto origin = paneOrigin (*t.pane);
            if (! inView (t.x))
                continue; // scrolled away: the lane runs to the edge
            // Down from the band to the deepest row, breaking under every audio cable and
            // every lower lane that runs past.
            const auto bottom = origin.y + t.deepest + 1.0f;
            run.inRack.startNewSubPath (t.x, lane);
            run.inRack.lineTo (t.x, bottom);
            for (const auto y : audioAt (t.x))
                if (y > lane && y < bottom)
                    run.gaps.push_back ({ t.x, y });
            for (int j = 0; j < patch.sourceCount; ++j)
                if (j != i && bandY (j) > lane && farthest[(size_t) j] >= t.x)
                    run.gaps.push_back ({ t.x, bandY (j) });
            auto shared = 0;
            for (const auto& socket : t.sockets)
            {
                const auto centre = origin + socket.centre.toFloat();
                const auto plugX = socket.column < 0 ? centre.x : centre.x - (float) socket.radius - 10.0f;
                if (! inView (plugX))
                    continue;
                const auto alongY = origin.y + (float) socket.rowTop + 1.0f + 2.0f * (float) (shared++ % 3);
                run.inRack.startNewSubPath (t.x, alongY);
                run.inRack.lineTo (plugX, alongY);
                run.inRack.lineTo (plugX, centre.y);
                Duct::Plug plug;
                plug.slot = t.pane->slot();
                plug.knob = socket.knob;
                plug.mover = socket.mover;
                plug.amount = socket.amount;
                plug.box = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ plugX, centre.y });
                plug.name = sourceName (patch, i);
                plugs.push_back (plug);
            }
        }
        if (! targets[(size_t) i].empty())
        {
            // Tile, down to the tray, left, up the margin, along the band.
            const juce::Point<float> out ((float) tile.getRight() - 12.0f, tileBottom);
            run.path.startNewSubPath (out);
            run.path.lineTo (out.x, trayY (i));
            run.path.lineTo (trunkX (i), trayY (i));
            run.path.lineTo (trunkX (i), lane);
            run.path.lineTo (farthest[(size_t) i], lane);
            run.ends.push_back (out);
            runs.push_back (std::move (run));
        }

        if (patch.source (i).kind != SourceKind::Envelope)
            continue;
        // An envelope's IN, and the cable the same way back from the block it follows: up
        // from its OUT jack to the band, left, down the margin, along the tray to the tile.
        const juce::Point<float> in ((float) tile.getX() + 12.0f, tileBottom);
        Duct::Socket socket;
        socket.source = i;
        socket.box = juce::Rectangle<float> (8.0f, 8.0f).withCentre (in);
        socket.colour = juce::Colours::transparentBlack;
        socket.tip = sourceName (patch, i) + " follows Input";
        const auto b = blockOf (patch.source (i).envelope.input);
        if (b >= 0 && b < patch.count)
        {
            const auto colour = p.block[(size_t) patch.module (b).type];
            socket.colour = colour;
            socket.tip = sourceName (patch, i) + " follows " + moduleName (patch, b);
            for (const auto& pane : panes)
                if (pane->slot() == b)
                {
                    Duct::Run from;
                    from.colour = colour;
                    from.lit = i == hovered;
                    const auto jackX = paneOrigin (*pane).x + (float) pane->getWidth() + (float) CableBand::jackSize * 0.5f + 2.0f;
                    const auto jackTop = (float) (blocksTop + CableBand::jackY - CableBand::jackSize / 2);
                    const auto x = juce::jlimit (viewLeft, viewRight, jackX);
                    const auto y = lane + 1.0f, left = trunkX (i) - 1.0f, low = trayY (i) + 1.0f;
                    from.path.startNewSubPath (x, inView (jackX) ? jackTop : y);
                    from.path.lineTo (x, y);
                    from.path.lineTo (left, y);
                    from.path.lineTo (left, low);
                    from.path.lineTo (in.x, low);
                    from.path.lineTo (in.x, in.y + 4.0f);
                    if (inView (jackX))
                        for (const auto ay : audioAt (x))
                            if (ay > y && ay < jackTop)
                                from.gaps.push_back ({ x, ay });
                    runs.push_back (std::move (from));
                }
        }
        sockets.push_back (socket);
    }
    const juce::Rectangle<int> rackView (rack.getX(), rack.getY(), rack.getMaximumVisibleWidth(), rackHeight);
    duct.set (rackView, tray, std::move (runs), std::move (plugs), std::move (sockets));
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
    const auto area = inside (frames().modulation);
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

    rack.setBounds (rackLeft, blocksTop, rackWidth, rackHeight + scrollBar + 2);
    layOutBlocks();
    layOutSources();

    // A dial with what moves it underneath.
    const auto moved = [] (Dial& d, MoverChip* chip, juce::Rectangle<int> cell)
    {
        d.setBounds (cell.removeFromTop (dialHeight));
        if (chip != nullptr)
            chip->setBounds (cell.removeFromTop (chipHeight));
    };
    auto morphArea = inside (f.morph);
    const auto knobMiddle = morphArea.getY() + (dialHeight - 16) / 2; // 16 is the dial's label
    auto random = inside (f.random).withY (knobMiddle - buttonSize / 2).withHeight (buttonSize);
    reroll.setBounds (random.removeFromLeft (cellWidth));
    random.removeFromLeft (6);
    reorder.setBounds (random.removeFromLeft (cellWidth));
    random.removeFromLeft (6);
    chainLock.setBounds (random.removeFromLeft (buttonSize));
    moved (morphTime.dial, &morphTimeChip, morphArea.removeFromRight (cellWidth));
    morphArea.removeFromRight (12);
    morph.setBounds (morphArea.withY (knobMiddle - buttonSize / 2).withHeight (buttonSize));

    auto out = inside (f.output);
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
