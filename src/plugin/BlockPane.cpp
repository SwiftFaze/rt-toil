#include "BlockPane.h"

namespace toil
{

void setSwitch (Processor& processor, const juce::String& name, bool on)
{
    auto* parameter = processor.parameters().getParameter (name);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (on ? 1.0f : 0.0f);
    parameter->endChangeGesture();
}

juce::StringArray moverChoices (const Patch& patch)
{
    juce::StringArray names { "None" };
    for (int i = 0; i < patch.sourceCount; ++i)
        names.add (sourceName (patch, i));
    return names;
}

Mover addSourceFor (Processor& processor, SourceKind kind)
{
    if (! processor.addSource (kind))
        return Mover::None;
    return moverOf (processor.shownPatch().sourceCount - 1);
}

void showLock (IconButton& lock, bool locked, const juce::String& what)
{
    lock.setToggleState (locked, juce::dontSendNotification);
    lock.setIcon (locked ? Icon::Locked : Icon::Unlocked);
    lock.setTooltip (locked ? "Unlock " + what + ", so Random can change it"
                            : "Lock " + what + ", so Random leaves it alone");
}

const char* blurbOf (Block b)
{
    switch (b)
    {
        case Block::Cuts:       return "chops, repeats and reverses";
        case Block::Databend:   return "damages it as if it were data";
        case Block::Grains:     return "clouds of tiny pieces";
        case Block::Spectral:   return "freezes, smears and shifts the spectrum";
        case Block::Metal:      return "rings at a pitch, like struck metal";
        case Block::Vca:        return "turns it down, or off";
        case Block::Distortion: return "drives, clips and folds";
        case Block::Delay:      return "echoes, and rings at short times";
        case Block::Slow:       return "slows down like tape";
        case Block::Feedback:   return "sends the end of the chain back in";
        case Block::Roll:       return "repeats that speed up or slow down";
        case Block::Laser:      return "turns hits into zaps";
        case Block::Mouth:      return "makes it talk in vowels";
        case Block::Sieve:      return "keeps only a few partials";
        case Block::Dive:       return "pitch dives on every hit";
        case Block::Split:      return "throws the stereo around";
        case Block::Code:       return "gates it in a euclidean rhythm";
        case Block::Rewind:     return "spins the record back";
        case Block::Spiral:     return "shifts it up or down forever";
        case Block::Ring:       return "ring modulation that jumps between notes";
    }
    return "";
}

namespace
{
// What each switch does, for its tooltip.
juce::String switchTip (Block type, int which)
{
    switch (type)
    {
        case Block::Cuts:  return "Keep the cuts on the beat";
        case Block::Vca:   return "Silence this block";
        case Block::Feedback: return "Time in notes, on the beat";
        case Block::Roll:  return "Play the repeats after the first backwards";
        case Block::Mouth: return "Slide from vowel to vowel instead of jumping";
        case Block::Dive:  return "Dive on every beat instead of on every hit";
        case Block::Code:  return "Silence the hits and let the rest through";
        case Block::Delay:
            return which == 0 ? "Time in notes, on the beat"
                 : which == 1 ? "Echoes bounce from side to side"
                              : "Changing the time bends the pitch, like tape, instead of crossfading";
        case Block::Slow:  return "Keep the pitch while slowing down. Off slows like tape, pitch and all.";
        default:
            break;
    }
    return {};
}
}

//==============================================================================

BlockPane::Bar::Bar (BlockPane& p) : pane (p)
{
    setTitle (juce::String (infoOf (p.kind).name));
    setTooltip ("Drag to move. Double-click to minimise.");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void BlockPane::Bar::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.raised);
    g.setColour (pane.on || isMouseOver() ? p.text : p.dim);
    g.setFont (labelFont());
    if (pane.folded)
    {
        // Set up the strip, read from the bottom like the obi.
        const juce::Graphics::ScopedSaveState saved (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi).translated (0.0f, (float) getHeight()));
        g.drawText (pane.name.toUpperCase(), 0, 0, getHeight() - 8, getWidth(), juce::Justification::centredRight, false);
        return;
    }
    g.setColour (p.line);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
    g.setColour (pane.on || isMouseOver() ? p.text : p.dim);
    g.drawFittedText (pane.name.toUpperCase(), 2, 0, getWidth() - 4, getHeight(), juce::Justification::centredLeft, 1, 0.8f);
}

void BlockPane::Bar::mouseDown (const juce::MouseEvent& e)
{
    grabX = e.getEventRelativeTo (&pane).x;
}

void BlockPane::Bar::mouseDrag (const juce::MouseEvent& e)
{
    if (! lifted && std::abs (e.getDistanceFromDragStartX()) < 5)
        return;
    lifted = true;
    // Measured from where it was grabbed. JUCE gives the mouse-down point relative to
    // where the pane is now, which runs away as the pane moves.
    if (pane.onLift)
        pane.onLift (pane, e.getEventRelativeTo (pane.getParentComponent()).x - grabX);
}

void BlockPane::Bar::mouseUp (const juce::MouseEvent&)
{
    if (! lifted)
        return;
    lifted = false;
    if (pane.onDrop)
        pane.onDrop();
}

void BlockPane::Bar::mouseDoubleClick (const juce::MouseEvent&)
{
    pane.processor.setModuleFolded (pane.index, ! pane.folded);
}

BlockPane::Power::Power (BlockPane& p) : Button ("Power"), pane (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
}

void BlockPane::Power::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.raised);
    if (! pane.folded)
    {
        g.setColour (p.line);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
    }
    const auto marker = getLocalBounds().withSizeKeepingCentre (10, 10);
    const auto colour = p.block[(size_t) pane.kind];
    if (pane.on)
    {
        g.setColour (colour);
        g.fillRect (marker);
    }
    else
    {
        g.setColour (over ? colour : p.faint);
        g.drawRect (marker);
    }
    if (over)
    {
        g.setColour (p.text);
        g.drawRect (marker.expanded (3));
    }
}

//==============================================================================

int BlockPane::columnsFor (Block type)
{
    const auto cellsNeeded = infoOf (type).knobCount + (switchCount (type) > 0 ? 1 : 0);
    return juce::jlimit (1, 3, (cellsNeeded + 2) / 3);
}

int BlockPane::widthFor (Block type, bool isFolded)
{
    return isFolded ? foldedWidth : edge + columnsFor (type) * cellWidth + edge;
}

BlockPane::BlockPane (Processor& p, int slot, Block type)
    : processor (p), index (slot), kind (type), name (infoOf (type).name), power (*this), bar (*this),
      remove (Icon::Cross, "Remove"),
      dice (Icon::Dice, "Randomise this block"),
      lock (Icon::Unlocked, "Lock from Random"),
      reset (Icon::Reset, "Reset to default"),
      fold (Icon::Minimise, "Minimise")
{
    power.onClick = [this] { processor.setModuleOn (index, ! on); };
    addAndMakeVisible (power);
    addAndMakeVisible (bar);
    remove.onClick = [this] { processor.removeModule (index); };
    addAndMakeVisible (remove);

    const auto& info = infoOf (type);
    for (int k = info.firstKnob; k < info.firstKnob + info.knobCount; ++k)
    {
        const auto& knob = knobInfo[(size_t) k];
        Cell cell;
        cell.knob = (Knob) k;
        cell.dial = std::make_unique<Dial> (knob.name);
        auto& dial = *cell.dial;
        dial.setRange (0.0, 1.0);
        dial.setValue (knob.initial, juce::dontSendNotification);
        dial.bipolar = knob.bipolar;
        dial.setDoubleClickReturnValue (true, knob.initial);
        dial.onTouch = [this] { processor.keepRoll(); };
        dial.onValueChange = [this, &dial, k] { processor.setKnob (index, (Knob) k, (float) dial.getValue()); };
        dial.valueText = [&dial, k] { return knobText ((Knob) k, (float) dial.getValue()); };
        addAndMakeVisible (dial);

        cell.chip = std::make_unique<MoverChip>();
        cell.chip->setTitle (juce::String (knob.name) + " movement");
        cell.chip->onChange = [this, k] (Mover mover, float amount) { processor.setMover (index, (Knob) k, mover, amount); };
        cell.chip->onCreate = [this] (SourceKind kind) { return addSourceFor (processor, kind); };
        addAndMakeVisible (*cell.chip);
        cells.push_back (std::move (cell));
    }

    for (int s = 0; s < switchCount (type); ++s)
    {
        auto& button = *switches.emplace_back (std::make_unique<OutlineButton> (info.switches[(size_t) s], switchTip (type, s)));
        button.onClick = [this, s, &button] { processor.setModuleSwitch (index, s, ! button.getToggleState()); };
        addAndMakeVisible (button);
    }

    dice.onClick = [this] { processor.rollOneModule (index); };
    lock.onClick = [this] { processor.setModuleLocked (index, ! processor.locks().module[(size_t) index]); };
    reset.onClick = [this]
    {
        processor.keepRoll();
        processor.resetModule (index);
    };
    fold.onClick = [this] { processor.setModuleFolded (index, ! folded); };
    for (auto* button : { &dice, &lock, &reset, &fold })
        addAndMakeVisible (button);
}

void BlockPane::refresh (const Patch& patch, const Movers::Sources& movers)
{
    if (index >= patch.count)
        return;
    const auto& m = patch.module (index);
    const auto newName = moduleName (patch, index);
    if (on != m.on || name != newName)
    {
        on = m.on;
        name = newName;
        power.setTooltip (on ? "Bypass" : "Turn on");
        power.repaint();
        bar.repaint();
        repaint();
    }
    if (folded != m.folded)
    {
        folded = m.folded;
        showFolded();
    }
    const auto names = moverChoices (patch);
    const auto alpha = on ? 1.0f : 0.45f;
    for (auto& cell : cells)
    {
        const auto k = (size_t) cell.knob;
        const auto value = m.value[k], amount = m.amount[k];
        const auto mover = m.mover[k];
        auto& dial = *cell.dial;
        if (! dial.isMouseButtonDown() && std::abs (dial.getValue() - value) > 1.0e-6)
            dial.setValue (value, juce::dontSendNotification);
        dial.setMotion (knobSpan (value, mover, amount, movers.unipolar[(size_t) mover]),
                        on ? movedValue (value, mover, amount, movers) : value, mover != Mover::None && amount > 0.0f);
        dial.setAlpha (alpha);
        cell.chip->setNames (names);
        cell.chip->set (mover, amount);
        cell.chip->setAlpha (alpha);
    }
    for (size_t s = 0; s < switches.size(); ++s)
    {
        switches[s]->setToggleState (m.switches[s], juce::dontSendNotification);
        switches[s]->setAlpha (alpha);
    }
    const auto locked = processor.locks().module[(size_t) index];
    lock.setToggleState (locked, juce::dontSendNotification);
    lock.setIcon (locked ? Icon::Locked : Icon::Unlocked);
    lock.setTooltip (locked ? "Unlock" : "Lock from Random");
}

// Minimised, only the power square, the name and the way back are left.
void BlockPane::showFolded()
{
    for (auto& cell : cells)
    {
        cell.dial->setVisible (! folded);
        cell.chip->setVisible (! folded);
    }
    for (auto& button : switches)
        button->setVisible (! folded);
    for (auto* c : std::initializer_list<juce::Component*> { &remove, &dice, &lock, &reset })
        c->setVisible (! folded);
    fold.setIcon (folded ? Icon::Expand : Icon::Minimise);
    fold.setTooltip (folded ? "Expand" : "Minimise");
    bar.setTooltip (folded ? "Drag to move. Double-click to expand." : "Drag to move. Double-click to minimise.");
    resized();
    repaint();
}

void BlockPane::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (folded ? p.raised : p.ground);
    g.setColour (p.line);
    g.fillRect (0, getHeight() - footHeight, getWidth(), 1);
    g.drawRect (getLocalBounds());
}

void BlockPane::paintOverChildren (juce::Graphics& g)
{
    if (! bar.lifted)
        return;
    g.setColour (paletteOf (*this).cyan);
    g.drawRect (getLocalBounds(), 2);
}

void BlockPane::resized()
{
    auto area = getLocalBounds().reduced (1);
    auto foot = getLocalBounds().removeFromBottom (footHeight).withTrimmedTop (1).reduced (4, 0);
    const auto icon = [] (juce::Rectangle<int> r) { return r.withSizeKeepingCentre (iconSize, iconSize); };

    if (folded)
    {
        power.setBounds (area.removeFromTop (barHeight - 1));
        fold.setBounds (icon (foot.withX (getWidth() / 2 - iconSize / 2).withWidth (iconSize)));
        bar.setBounds (area.withTrimmedBottom (footHeight - 1));
        return;
    }

    auto top = area.removeFromTop (barHeight - 1);
    power.setBounds (top.removeFromLeft (barHeight));
    remove.setBounds (icon (top.removeFromRight (barHeight)));
    bar.setBounds (top);

    dice.setBounds (icon (foot.removeFromLeft (iconSize)));
    foot.removeFromLeft (2);
    lock.setBounds (icon (foot.removeFromLeft (iconSize)));
    fold.setBounds (icon (foot.removeFromRight (iconSize)));
    foot.removeFromRight (2);
    reset.setBounds (icon (foot.removeFromRight (iconSize)));

    const auto across = columnsFor (kind);
    const auto cellAt = [&] (int i)
    {
        return juce::Rectangle<int> (edge + (i % across) * cellWidth, barHeight + edge / 2 + (i / across) * cellHeight, cellWidth, cellHeight);
    };
    for (size_t i = 0; i < cells.size(); ++i)
    {
        auto cell = cellAt ((int) i).reduced (2, 2);
        cells[i].chip->setBounds (cell.removeFromBottom (14));
        cells[i].dial->setBounds (cell);
    }

    // The switches share the cell after the knobs: full width, stacked from the top of it.
    if (! switches.empty())
    {
        constexpr int switchGap = 4;
        const auto count = (int) switches.size();
        const auto switchHeight = juce::jmin (22, (cellHeight - 4 - switchGap * (count - 1)) / count);
        const auto cell = cellAt ((int) cells.size()).reduced (4, 0);
        const auto stack = count * (switchHeight + switchGap) - switchGap;
        auto y = cell.getY() + (cellHeight - 14 - stack) / 2; // level with the dials, clear of the chip row
        y = juce::jmax (cell.getY() + 2, y);
        for (auto& button : switches)
        {
            button->setBounds (cell.getX(), y, cell.getWidth(), switchHeight);
            y += switchHeight + switchGap;
        }
    }
}

//==============================================================================

CableBand::CableBand (Processor& p) : processor (p)
{
    setTooltip ("Patch cables. Click a block's jack to choose where it takes its sound from, "
                "or drag from one jack to a later one. Blocks nothing takes from are mixed at OUT.");
}

void CableBand::setLayout (std::vector<juce::Range<int>> panes, int newEnd, int liftedFrom, int liftedTo)
{
    spans = std::move (panes);
    end = newEnd;
    liftFrom = liftedFrom;
    liftTo = liftedTo;
    repaint();
}

void CableBand::refresh (const Patch& shown)
{
    auto changed = shown.count != patch.count;
    for (int i = 0; ! changed && i < shown.count; ++i)
        changed = shown.module (i).input != patch.module (i).input || shown.module (i).from != patch.module (i).from
               || shown.module (i).type != patch.module (i).type || shown.module (i).on != patch.module (i).on;
    patch = shown;
    if (changed)
        repaint();
}

juce::Point<float> CableBand::jackPoint (int jack) const
{
    const auto y = (float) height * 0.5f + 1.0f;
    if (jack == dryJack)
        return { 20.0f, y };
    if (jack == outJack)
        return { (float) end - 4.0f, y };
    if (jack < 0 || jack >= (int) spans.size())
        return { 0.0f, y };
    const auto span = spans[(size_t) jack]; // a minimised block's jack stays on its strip
    return { (float) juce::jmin (span.getStart() + 34, span.getStart() + span.getLength() / 2), y };
}

int CableBand::jackAt (juce::Point<int> at) const
{
    for (int s = 0; s < (int) spans.size() && s < patch.count; ++s)
        if (std::abs ((float) at.x - jackPoint (s).x) < 10.0f)
            return s;
    if (patch.count > 0 && at.x < 24)
        return dryJack;
    if (patch.count > 0 && std::abs (at.x - end) < 30)
        return outJack;
    return noJack;
}

void CableBand::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.ground);
    // While a block is dragged, the cables it would leave if dropped where it is now.
    auto drawn = patch;
    const auto lifting = liftFrom >= 0;
    if (lifting)
        moveModule (drawn, liftFrom, liftTo);
    if (drawn.count == 0 || spans.size() < (size_t) drawn.count)
        return;

    const auto cable = [&] (juce::Point<float> a, juce::Point<float> b, juce::Colour colour, bool dashed)
    {
        juce::Path path;
        path.startNewSubPath (a);
        const auto lift = juce::jmin ((float) height * 0.5f, std::abs (b.x - a.x) / 40.0f + 2.0f);
        path.quadraticTo ((a.x + b.x) * 0.5f, a.y - lift * 2.0f, b.x, b.y);
        g.setColour (colour);
        if (dashed)
        {
            juce::Path dashes;
            const float pattern[] { 4.0f, 3.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (dashes, path, pattern, 2);
            g.fillPath (dashes);
        }
        else
        {
            g.strokePath (path, juce::PathStrokeType (1.5f));
        }
    };

    // Where each block's sound comes from.
    g.setFont (labelFont().withHeight (9.0f));
    g.setColour (p.dim);
    g.drawText ("IN", 0, 0, 16, height, juce::Justification::centredLeft);
    g.drawText ("OUT", end, 0, 30, height, juce::Justification::centredLeft);
    std::vector<bool> taken ((size_t) drawn.count, false);
    for (int s = 0; s < drawn.count; ++s)
    {
        const auto& m = drawn.module (s);
        const auto to = jackPoint (s);
        if (m.input == previousBlock)
        {
            const auto from = s == 0 ? jackPoint (dryJack) : jackPoint (s - 1);
            g.setColour (p.lineStrong);
            g.drawLine ({ from, to }, 1.0f);
            if (s > 0)
                taken[(size_t) s - 1] = true;
        }
        else if (m.input == dryInput)
        {
            cable (jackPoint (dryJack), to, p.text, false);
        }
        else
        {
            const auto b = blockOf (m.input);
            taken[(size_t) b] = true;
            cable (jackPoint (b), to, p.block[(size_t) drawn.module (b).type], false);
        }
    }
    // Blocks nothing takes from run on to the end.
    for (int s = 0; s < drawn.count; ++s)
        if (! taken[(size_t) s])
        {
            if (s == drawn.count - 1)
            {
                g.setColour (p.lineStrong);
                g.drawLine ({ jackPoint (s), jackPoint (outJack) }, 1.0f);
            }
            else
            {
                cable (jackPoint (s), jackPoint (outJack), p.block[(size_t) drawn.module (s).type], false);
            }
        }
    // What each Feedback block sends back, dashed.
    for (int s = 0; s < drawn.count; ++s)
    {
        const auto& m = drawn.module (s);
        if (m.type != Block::Feedback)
            continue;
        const auto b = blockOf (m.from);
        cable (b < 0 ? jackPoint (outJack) : jackPoint (b), jackPoint (s),
               b < 0 ? p.dim : p.block[(size_t) drawn.module (b).type], true);
    }

    // The jacks: filled when the mouse is on them, cyan where a drag would land, and on
    // the block being moved.
    for (int s = 0; s < drawn.count; ++s)
    {
        const auto c = jackPoint (s);
        const auto box = juce::Rectangle<float> (8.0f, 8.0f).withCentre (c);
        const auto target = (dragging && hover == s && s != dragFrom) || (lifting && s == liftTo);
        g.setColour (target ? p.cyan : hover == s ? p.text : p.ground);
        g.fillRect (box);
        g.setColour (target ? p.cyan : p.block[(size_t) drawn.module (s).type].withMultipliedAlpha (drawn.module (s).on ? 1.0f : 0.45f));
        g.drawRect (box, 1.5f);
    }
    if (dragging)
    {
        g.setColour (p.cyan);
        g.drawLine ({ jackPoint (dragFrom), dragAt.toFloat() }, 1.5f);
    }
}

void CableBand::mouseMove (const juce::MouseEvent& e)
{
    const auto now = jackAt (e.getPosition());
    if (now != hover)
    {
        hover = now;
        setMouseCursor (now >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void CableBand::mouseExit (const juce::MouseEvent&)
{
    hover = noJack;
    repaint();
}

void CableBand::mouseDown (const juce::MouseEvent& e)
{
    dragFrom = jackAt (e.getPosition());
    dragging = false;
}

void CableBand::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFrom < 0 || e.getDistanceFromDragStart() < 4)
        return;
    dragging = true;
    dragAt = e.getPosition();
    hover = jackAt (dragAt);
    repaint();
}

void CableBand::mouseUp (const juce::MouseEvent& e)
{
    const auto from = dragFrom;
    dragFrom = noJack;
    if (dragging)
    {
        dragging = false;
        connect (from, jackAt (e.getPosition()));
        repaint();
        return;
    }
    if (from >= 0)
        showMenu (from);
}

// Dragging from an earlier block to a later one patches the later one's input. Onto a
// Feedback block from any block, or from OUT, sets what it sends back.
void CableBand::connect (int from, int to)
{
    if (from < 0 || from == to || to == noJack)
        return;
    if (to == dryJack)
    {
        processor.setInput (from, dryInput);
        return;
    }
    if (to == outJack)
    {
        if (patch.module (from).type == Block::Feedback)
            processor.setReturn (from, chainEnd);
        return;
    }
    if (from < to)
        processor.setInput (to, fromBlock (from));
    else if (patch.module (to).type == Block::Feedback)
        processor.setReturn (to, fromBlock (from));
    else if (patch.module (from).type == Block::Feedback)
        processor.setReturn (from, fromBlock (to));
}

namespace
{
constexpr int inputBase = 1, returnBase = 100; // menu ids
}

void CableBand::showMenu (int slot)
{
    if (slot >= patch.count)
        return;
    const auto& m = patch.module (slot);
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addSectionHeader (moduleName (patch, slot).toUpperCase() + " TAKES ITS SOUND FROM");
    menu.addItem (inputBase + previousBlock, slot == 0 ? juce::String ("The input") : "The block before: " + moduleName (patch, slot - 1),
                  true, m.input == previousBlock);
    if (slot > 0)
    {
        menu.addItem (inputBase + dryInput, "The dry input, beside the chain", true, m.input == dryInput);
        for (int b = 0; b < slot - 1; ++b)
            menu.addItem (inputBase + fromBlock (b), moduleName (patch, b), true, m.input == fromBlock (b));
    }
    if (m.type == Block::Feedback)
    {
        menu.addSectionHeader ("AND SENDS BACK");
        menu.addItem (returnBase + chainEnd, "What comes out of the chain", true, m.from == chainEnd);
        for (int b = 0; b < patch.count; ++b)
            menu.addItem (returnBase + fromBlock (b), moduleName (patch, b), true, m.from == fromBlock (b));
    }
    const auto at = jackPoint (slot).toInt();
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (at.x - 4, 0, 8, height))),
                        [safe = juce::Component::SafePointer<CableBand> (this), slot] (int picked)
    {
        if (safe == nullptr || picked <= 0)
            return;
        if (picked >= returnBase)
            safe->processor.setReturn (slot, (Route) (picked - returnBase));
        else
            safe->processor.setInput (slot, (Route) (picked - inputBase));
    });
}

//==============================================================================

AddTile::AddTile (Processor& p)
    : processor (p),
      add (Icon::Plus, "Add a block to the end of the chain"),
      lock (Icon::Unlocked, "Lock the chain, so Random keeps these blocks and only changes their settings")
{
    add.onClick = [this, safe = juce::Component::SafePointer<AddTile> (this)]
    {
        // Grouped by what they do to the sound, so nine names are quick to scan.
        struct Group { const char* name; std::initializer_list<Block> blocks; };
        const Group groups[] {
            { "RHYTHM", { Block::Cuts, Block::Roll, Block::Code, Block::Rewind } },
            { "PITCH AND TIME", { Block::Slow, Block::Dive, Block::Delay, Block::Feedback, Block::Spiral } },
            { "DAMAGE", { Block::Databend, Block::Distortion, Block::Ring } },
            { "TONE", { Block::Grains, Block::Spectral, Block::Sieve, Block::Metal, Block::Laser, Block::Mouth } },
            { "LEVEL AND SPACE", { Block::Vca, Block::Split } },
        };
        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        for (const auto& group : groups)
        {
            menu.addSectionHeader (group.name);
            for (const auto type : group.blocks)
            {
                juce::PopupMenu::Item item (infoOf (type).name);
                item.setID ((int) type + 1).setEnabled (! full);
                item.shortcutKeyDescription = blurbOf (type);
                menu.addItem (item);
            }
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (add), [safe] (int picked)
        {
            if (safe != nullptr && picked > 0)
                safe->processor.addModule ((Block) (picked - 1));
        });
    };
    addAndMakeVisible (add);
    lock.onClick = [this] { processor.setChainLocked (! processor.locks().chain); };
    addAndMakeVisible (lock);
}

void AddTile::refresh (const Patch& patch)
{
    full = patch.count >= maxModules;
    add.setEnabled (! full);
    add.setTooltip (full ? "The chain is full. Remove a block to add another." : "Add a block to the end of the chain");
    const auto locked = processor.locks().chain;
    showLock (lock, locked, "the chain");
    if (! locked)
        lock.setTooltip ("Lock the chain, so Random keeps these blocks and only changes their settings");
}

void AddTile::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.setColour (p.line);
    g.drawRect (getLocalBounds());
    g.fillRect (0, getHeight() - BlockPane::footHeight, getWidth(), 1);
    g.setColour (p.dim);
    g.setFont (labelFont());
    g.drawText (full ? "FULL" : "ADD", getLocalBounds().withTrimmedTop (BlockPane::barHeight + 44).withHeight (16), juce::Justification::centred);
}

void AddTile::resized()
{
    add.setBounds (getLocalBounds().withTrimmedTop (BlockPane::barHeight).withHeight (44).withSizeKeepingCentre (36, 36));
    lock.setBounds (getLocalBounds().removeFromBottom (BlockPane::footHeight).withSizeKeepingCentre (BlockPane::iconSize, BlockPane::iconSize));
}

} // namespace toil
