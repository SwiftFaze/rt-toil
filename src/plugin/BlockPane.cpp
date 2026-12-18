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
        case Block::Sieve:      return "keeps only a few partials";
        case Block::Dive:       return "pitch dives on every hit";
        case Block::Split:      return "throws the stereo around";
        case Block::Code:       return "gates it in a euclidean rhythm";
        case Block::Rewind:     return "spins the record back";
        case Block::Spiral:     return "shifts it up or down forever";
        case Block::Ott:        return "squashes quiet and loud together";
        case Block::Boost:      return "turns it up, to drive what follows";
        case Block::Switch:     return "flips between two sounds";
        case Block::Mix:        return "blends two sounds";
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
        case Block::Switch: return "Flip on hits instead of on the beat";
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
    pane.processor.setFolded (pane.index, ! pane.folded);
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
        addChildComponent (*cell.chip); // the cable shows what moves it; the chip only holds the menu
        dial.chip = cell.chip.get();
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
    fold.onClick = [this] { processor.setFolded (index, ! folded); };
    for (auto* button : { &dice, &lock, &reset, &fold })
        addAndMakeVisible (button);
}

std::vector<BlockPane::Socket> BlockPane::sockets (const Patch& patch) const
{
    std::vector<Socket> out;
    if (index >= patch.count)
        return out;
    const auto& m = patch.module (index);
    for (const auto& cell : cells)
    {
        const auto k = (size_t) cell.knob;
        if (m.mover[k] == Mover::None || m.amount[k] <= 0.0f)
            continue;
        if (folded)
        {
            out.push_back ({ m.mover[k], cell.knob, m.amount[k], { getWidth() / 2, height - footHeight - 10 }, 4, -1, height - footHeight - 11 });
            continue;
        }
        // As the dial draws it: the label along the bottom, the knob centred above.
        auto knobArea = cell.dial->getBounds().withTrimmedBottom (16);
        const auto radius = juce::jmin (knobArea.getWidth(), knobArea.getHeight()) / 2 - 6;
        const auto column = (cell.dial->getX() - edge) / cellWidth;
        const auto row = (cell.dial->getY() - barHeight - edge / 2) / cellHeight;
        out.push_back ({ m.mover[k], cell.knob, m.amount[k], knobArea.getCentre(), radius, column,
                         barHeight + edge / 2 + row * cellHeight });
    }
    return out;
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
        dial.setLit (lit != Mover::None && mover == lit && amount > 0.0f);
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
        cells[i].dial->setBounds (cellAt ((int) i).reduced (2, 2));
    }

    // The switches share the cell after the knobs: full width, stacked from the top of it.
    if (! switches.empty())
    {
        constexpr int switchGap = 4;
        const auto count = (int) switches.size();
        const auto switchHeight = juce::jmin (22, (cellHeight - 4 - switchGap * (count - 1)) / count);
        const auto cell = cellAt ((int) cells.size()).reduced (4, 0);
        const auto stack = count * (switchHeight + switchGap) - switchGap;
        auto y = cell.getY() + (cellHeight - 16 - stack) / 2; // level with the knobs, above the label row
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
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
}

void CableBand::setLayout (std::vector<juce::Range<int>> panes, int liftedFrom, int liftedTo)
{
    spans = std::move (panes);
    liftFrom = liftedFrom;
    liftTo = liftedTo;
    rebuild();
}

std::vector<float> CableBand::crossings (float x) const
{
    std::vector<float> ys;
    for (const auto& cable : cables)
    {
        juce::PathFlatteningIterator it (cable.path);
        while (it.next())
            if (it.x1 != it.x2 && (it.x1 - x) * (it.x2 - x) <= 0.0f)
                ys.push_back (it.y1 + (it.y2 - it.y1) * (x - it.x1) / (it.x2 - it.x1));
    }
    return ys;
}

void CableBand::refresh (const Patch& shown)
{
    auto changed = shown.count != patch.count;
    for (int i = 0; ! changed && i < shown.count; ++i)
    {
        const auto& a = shown.module (i);
        const auto& b = patch.module (i);
        changed = a.input != b.input || a.second != b.second || a.from != b.from || a.type != b.type || a.on != b.on;
    }
    patch = shown;
    if (changed)
    {
        selected = -1;
        rebuild();
    }
}

juce::Point<float> CableBand::centre (Jack jack) const
{
    const auto y = (float) jackY;
    const auto half = (float) jackSize * 0.5f + 2.0f; // a jack sits in the gap, just clear of its block
    switch (jack.kind)
    {
        case Kind::Dry: return { (float) lead * 0.5f, y };
        case Kind::In:  return { (float) spans[(size_t) jack.slot].getStart() - half, y };
        case Kind::Out: return { (float) spans[(size_t) jack.slot].getEnd() + half, y };
        case Kind::Mix: return { (float) spans.back().getEnd() + (float) gap + (float) lead * 0.5f, y };
        case Kind::Rtn:
        {
            const auto span = spans[(size_t) jack.slot];
            return { (float) juce::jmax (span.getStart() + 14, span.getEnd() - 20), (float) height - 7.0f };
        }
        case Kind::In2: return { (float) spans[(size_t) jack.slot].getStart() + 8.0f, (float) height - 7.0f };
    }
    return {};
}

std::vector<CableBand::Jack> CableBand::jacks() const
{
    std::vector<Jack> all;
    if (drawn.count == 0 || spans.size() < (size_t) drawn.count)
        return all;
    all.push_back ({ Kind::Dry, -1 });
    for (int s = 0; s < drawn.count; ++s)
    {
        all.push_back ({ Kind::In, s });
        all.push_back ({ Kind::Out, s });
        if (drawn.module (s).type == Block::Feedback)
            all.push_back ({ Kind::Rtn, s });
        if (hasSecondInput (drawn.module (s).type))
            all.push_back ({ Kind::In2, s });
    }
    all.push_back ({ Kind::Mix, -1 });
    return all;
}

std::optional<CableBand::Jack> CableBand::jackAt (juce::Point<int> at) const
{
    // The nearest jack within reach, so neighbouring OUT and IN jacks never fight.
    std::optional<Jack> best;
    auto bestDistance = 12.0f;
    for (const auto& jack : jacks())
    {
        const auto d = centre (jack).getDistanceFrom (at.toFloat());
        if (d < bestDistance)
        {
            bestDistance = d;
            best = jack;
        }
    }
    return best;
}

int CableBand::cableAt (juce::Point<int> at) const
{
    for (int i = (int) cables.size(); --i >= 0;)
    {
        const auto& cable = cables[(size_t) i];
        if (! cable.removable)
            continue;
        juce::Point<float> nearest;
        cable.path.getNearestPoint (at.toFloat(), nearest);
        if (nearest.getDistanceFrom (at.toFloat()) < 5.0f)
            return i;
    }
    return -1;
}

int CableBand::cableInto (Jack jack) const
{
    for (int i = 0; i < (int) cables.size(); ++i)
        if (cables[(size_t) i].removable && cables[(size_t) i].to == jack)
            return i;
    return -1;
}

// Every cable of the patch as drawn: the plain chain as short links between neighbours,
// branches arcing through the band, unused outputs running on to OUT, returns dashed.
void CableBand::rebuild()
{
    drawn = patch;
    if (liftFrom >= 0)
        moveModule (drawn, liftFrom, liftTo);
    cables.clear();
    if (drawn.count == 0 || spans.size() < (size_t) drawn.count)
    {
        repaint();
        return;
    }
    int branches = 0;
    const auto arc = [&] (juce::Point<float> a, juce::Point<float> b)
    {
        const auto top = (float) modLanes + 3.0f + (float) (branches++ % 3) * 3.0f;
        const auto dir = b.x >= a.x ? 1.0f : -1.0f;
        juce::Path path;
        path.startNewSubPath (a);
        path.cubicTo (a.x + 8.0f * dir, a.y, a.x + 8.0f * dir, top, a.x + 16.0f * dir, top);
        path.lineTo (b.x - 16.0f * dir, top);
        path.cubicTo (b.x - 8.0f * dir, top, b.x - 8.0f * dir, b.y, b.x, b.y);
        return path;
    };
    const auto straight = [] (juce::Point<float> a, juce::Point<float> b)
    {
        juce::Path path;
        path.startNewSubPath (a);
        path.lineTo (b);
        return path;
    };

    std::vector<bool> taken ((size_t) drawn.count, false);
    for (int s = 0; s < drawn.count; ++s)
    {
        const auto& m = drawn.module (s);
        const Jack to { Kind::In, s };
        if (m.input == previousBlock)
        {
            const Jack from = s == 0 ? Jack { Kind::Dry, -1 } : Jack { Kind::Out, s - 1 };
            cables.push_back ({ from, to, Cable::plain, false, false, straight (centre (from), centre (to)) });
            if (s > 0)
                taken[(size_t) s - 1] = true;
        }
        else if (m.input == dryInput)
        {
            const Jack from { Kind::Dry, -1 };
            cables.push_back ({ from, to, Cable::dry, false, true, arc (centre (from), centre (to)) });
        }
        else
        {
            const auto b = blockOf (m.input);
            taken[(size_t) b] = true;
            const Jack from { Kind::Out, b };
            cables.push_back ({ from, to, b, false, true, arc (centre (from), centre (to)) });
        }
    }
    // A Switch or Mix block's second sound: the dry input unless patched.
    for (int s = 0; s < drawn.count; ++s)
    {
        const auto& m = drawn.module (s);
        if (! hasSecondInput (m.type))
            continue;
        const Jack to { Kind::In2, s };
        const auto b = m.second == previousBlock ? s - 1 : blockOf (m.second);
        if (b >= 0)
        {
            taken[(size_t) b] = true;
            const Jack from { Kind::Out, b };
            cables.push_back ({ from, to, b, false, true, arc (centre (from), centre (to)) });
        }
        else
        {
            const Jack from { Kind::Dry, -1 };
            cables.push_back ({ from, to, Cable::dry, false, false, arc (centre (from), centre (to)) });
        }
    }
    const Jack mix { Kind::Mix, -1 };
    for (int s = 0; s < drawn.count; ++s)
        if (! taken[(size_t) s])
        {
            const Jack from { Kind::Out, s };
            const auto last = s == drawn.count - 1;
            cables.push_back ({ from, mix, last ? Cable::plain : s, false, false,
                                last ? straight (centre (from), centre (mix)) : arc (centre (from), centre (mix)) });
        }
    for (int s = 0; s < drawn.count; ++s)
    {
        const auto& m = drawn.module (s);
        if (m.type != Block::Feedback)
            continue;
        const auto b = blockOf (m.from);
        const Jack from = b < 0 ? mix : Jack { Kind::Out, b };
        cables.push_back ({ from, { Kind::Rtn, s }, b < 0 ? Cable::faint : b, true, b >= 0, arc (centre (from), centre ({ Kind::Rtn, s })) });
    }
    if (selected >= (int) cables.size())
        selected = -1;
    repaint();
}

void CableBand::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    if (drawn.count == 0 || spans.size() < (size_t) drawn.count)
        return;

    const auto lifting = liftFrom >= 0;
    for (int i = 0; i < (int) cables.size(); ++i)
    {
        const auto& cable = cables[(size_t) i];
        if (pickedUp.has_value() && dragging && cable.removable && cable.to == *pickedUp)
            continue; // in the hand
        const auto width = i == selected ? 3.0f : i == hoverCable ? 2.5f : 1.5f;
        g.setColour (cable.tone >= 0 ? p.block[(size_t) drawn.module (cable.tone).type]
                     : cable.tone == Cable::dry ? p.text : cable.tone == Cable::faint ? p.dim : p.lineStrong);
        if (cable.dashed)
        {
            juce::Path dashes;
            const float pattern[] { 4.0f, 3.0f };
            juce::PathStrokeType (width).createDashedStroke (dashes, cable.path, pattern, 2);
            g.fillPath (dashes);
        }
        else
        {
            g.strokePath (cable.path, juce::PathStrokeType (width));
        }
    }

    g.setFont (labelFont().withHeight (9.0f));
    g.setColour (p.dim);
    const auto dry = centre ({ Kind::Dry, -1 }), mix = centre ({ Kind::Mix, -1 });
    g.drawText ("IN", juce::Rectangle<float> (dry.x - 14.0f, (float) height - 13.0f, 28.0f, 12.0f), juce::Justification::centred);
    g.drawText ("OUT", juce::Rectangle<float> (mix.x - 14.0f, (float) height - 13.0f, 28.0f, 12.0f), juce::Justification::centred);

    // The jacks: outlined in the colour of what they carry, filled under the mouse, cyan
    // where a cable in the hand would land, and on the block being moved.
    const auto selectedCable = selected >= 0 ? &cables[(size_t) selected] : nullptr;
    for (const auto& jack : jacks())
    {
        const auto c = centre (jack);
        const auto box = juce::Rectangle<float> ((float) jackSize, (float) jackSize).withCentre (c);
        const auto valid = dragging && dragSource.has_value() && hover.has_value() && *hover == jack && accepts (*dragSource, jack);
        const auto moving = lifting && jack.slot == liftTo && (jack.kind == Kind::In || jack.kind == Kind::Out);
        const auto end = selectedCable != nullptr && (selectedCable->from == jack || selectedCable->to == jack);
        const auto edge = jack.slot < 0 ? p.text
                        : p.block[(size_t) drawn.module (jack.slot).type].withMultipliedAlpha (drawn.module (jack.slot).on ? 1.0f : 0.45f);
        g.setColour (valid || moving ? p.cyan : hover.has_value() && *hover == jack && ! dragging ? p.text : p.ground);
        g.fillRect (box);
        g.setColour (valid || moving ? p.cyan : end ? p.text : edge);
        g.drawRect (box, end ? 2.0f : 1.5f);
        if (jack.kind == Kind::Rtn)
        {
            g.setColour (p.dim);
            g.drawText ("RTN", juce::Rectangle<float> (box.getX() - 26.0f, box.getY() - 1.0f, 24.0f, 12.0f), juce::Justification::centredRight);
        }
        if (jack.kind == Kind::In2)
        {
            g.setColour (p.dim);
            g.drawText ("IN 2", juce::Rectangle<float> (box.getRight() + 3.0f, box.getY() - 1.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
        }
    }
    if (dragging && dragSource.has_value())
    {
        g.setColour (p.cyan);
        g.drawLine ({ centre (*dragSource), dragAt.toFloat() }, 1.5f);
    }
}

bool CableBand::hitTest (int x, int y)
{
    if (dragging || liftFrom >= 0)
        return dragging;
    return jackAt ({ x, y }).has_value() || cableAt ({ x, y }) >= 0;
}

void CableBand::mouseMove (const juce::MouseEvent& e)
{
    const auto jack = jackAt (e.getPosition());
    const auto cable = jack.has_value() ? -1 : cableAt (e.getPosition());
    if (jack != hover || cable != hoverCable)
    {
        hover = jack;
        hoverCable = cable;
        setMouseCursor (jack.has_value() || cable >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void CableBand::mouseExit (const juce::MouseEvent&)
{
    hover.reset();
    hoverCable = -1;
    repaint();
}

void CableBand::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    dragSource.reset();
    pickedUp.reset();
    const auto jack = jackAt (e.getPosition());
    if (jack.has_value())
    {
        if (e.mods.isPopupMenu())
        {
            if (jack->kind == Kind::In || jack->kind == Kind::In2 || jack->kind == Kind::Rtn)
                showMenu (jack->slot);
            return;
        }
        // Grabbing the plugged end of a cable picks the cable up; anywhere else starts one.
        const auto plugged = jack->kind == Kind::In || jack->kind == Kind::In2 || jack->kind == Kind::Rtn ? cableInto (*jack) : -1;
        if (plugged >= 0)
        {
            pickedUp = jack;
            dragSource = cables[(size_t) plugged].from;
        }
        else
        {
            dragSource = jack;
        }
        return;
    }
    const auto cable = cableAt (e.getPosition());
    selected = cable;
    if (cable >= 0)
        grabKeyboardFocus();
    repaint();
}

void CableBand::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragSource.has_value() || e.getDistanceFromDragStart() < 4)
        return;
    dragging = true;
    selected = -1;
    dragAt = e.getPosition();
    hover = jackAt (dragAt);
    repaint();
}

void CableBand::mouseUp (const juce::MouseEvent& e)
{
    const auto source = dragSource;
    const auto held = pickedUp;
    const auto wasDragging = dragging;
    dragging = false;
    dragSource.reset();
    pickedUp.reset();
    if (! wasDragging || ! source.has_value())
    {
        repaint();
        return;
    }
    const auto target = jackAt (e.getPosition());
    if (held.has_value())
    {
        if (target.has_value() && *target == *held)
        {
            repaint();
            return; // put back where it was
        }
        const auto index = cableInto (*held);
        if (index >= 0)
            unplug (cables[(size_t) index]);
    }
    if (target.has_value() && accepts (*source, *target))
        plug (*source, *target);
    repaint();
}

void CableBand::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto cable = cableAt (e.getPosition());
    if (cable >= 0)
        unplug (cables[(size_t) cable]);
}

bool CableBand::keyPressed (const juce::KeyPress& key)
{
    if (selected < 0 || ! (key.isKeyCode (juce::KeyPress::deleteKey) || key.isKeyCode (juce::KeyPress::backspaceKey)))
        return false;
    unplug (cables[(size_t) selected]);
    selected = -1;
    return true;
}

void CableBand::focusLost (FocusChangeType)
{
    selected = -1;
    repaint();
}

// Whether a cable can run between two jacks, dragged either way round: the dry input or
// an earlier block's OUT into a block's IN, or any block's OUT or the end of the chain
// into a Feedback block's RTN.
bool CableBand::accepts (Jack a, Jack b) const
{
    if (a.isSource() == b.isSource())
        return false;
    const auto& source = a.isSource() ? a : b;
    const auto& target = a.isSource() ? b : a;
    if (target.kind == Kind::In || target.kind == Kind::In2)
        return source.kind == Kind::Dry || (source.kind == Kind::Out && source.slot < target.slot);
    if (target.kind == Kind::Rtn)
        return source.kind == Kind::Out || source.kind == Kind::Mix;
    return false;
}

void CableBand::plug (Jack a, Jack b)
{
    if (! accepts (a, b))
        return;
    const auto& source = a.isSource() ? a : b;
    const auto& target = a.isSource() ? b : a;
    if (target.kind == Kind::In)
    {
        const auto s = target.slot;
        const auto route = source.kind == Kind::Dry ? (s == 0 ? previousBlock : dryInput)
                         : source.slot == s - 1 ? previousBlock : fromBlock (source.slot);
        processor.setInput (s, route);
    }
    else if (target.kind == Kind::In2)
    {
        processor.setSecond (target.slot, source.kind == Kind::Dry ? dryInput : fromBlock (source.slot));
    }
    else
    {
        processor.setReturn (target.slot, source.kind == Kind::Mix ? chainEnd : fromBlock (source.slot));
    }
}

// An IN always has a cable: pulled out, it goes back to the block before. A return goes
// back to the end of the chain.
void CableBand::unplug (const Cable& cable)
{
    if (! cable.removable)
        return;
    if (cable.to.kind == Kind::In)
        processor.setInput (cable.to.slot, previousBlock);
    else if (cable.to.kind == Kind::In2)
        processor.setSecond (cable.to.slot, dryInput);
    else if (cable.to.kind == Kind::Rtn)
        processor.setReturn (cable.to.slot, chainEnd);
}

juce::String CableBand::nameOf (Jack jack) const
{
    switch (jack.kind)
    {
        case Kind::Dry: return "Input";
        case Kind::Mix: return "Output";
        case Kind::In:  return moduleName (drawn, jack.slot) + " in";
        case Kind::In2: return moduleName (drawn, jack.slot) + " in 2";
        case Kind::Out: return moduleName (drawn, jack.slot) + " out";
        case Kind::Rtn: return moduleName (drawn, jack.slot) + " return";
    }
    return {};
}

juce::String CableBand::getTooltip()
{
    const auto at = getMouseXYRelative();
    if (const auto jack = jackAt (at))
        return nameOf (*jack);
    if (cableAt (at) >= 0)
        return "Double-click or Delete to remove";
    return {};
}

namespace
{
constexpr int inputBase = 1, returnBase = 100, secondBase = 200; // menu ids
}

void CableBand::showMenu (int slot)
{
    if (slot >= patch.count)
        return;
    const auto& m = patch.module (slot);
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addSectionHeader (moduleName (patch, slot).toUpperCase() + " IN");
    menu.addItem (inputBase + previousBlock, slot == 0 ? juce::String ("Input") : moduleName (patch, slot - 1), true, m.input == previousBlock);
    if (slot > 0)
    {
        menu.addItem (inputBase + dryInput, "Input (dry)", true, m.input == dryInput);
        for (int b = 0; b < slot - 1; ++b)
            menu.addItem (inputBase + fromBlock (b), moduleName (patch, b), true, m.input == fromBlock (b));
    }
    if (hasSecondInput (m.type))
    {
        menu.addSectionHeader ("IN 2");
        menu.addItem (secondBase + dryInput, "Input (dry)", true, m.second == dryInput);
        for (int b = 0; b < slot; ++b)
            menu.addItem (secondBase + fromBlock (b), moduleName (patch, b), true,
                          m.second == fromBlock (b) || (b == slot - 1 && m.second == previousBlock));
    }
    if (m.type == Block::Feedback)
    {
        menu.addSectionHeader ("RETURN");
        menu.addItem (returnBase + chainEnd, "Output", true, m.from == chainEnd);
        for (int b = 0; b < patch.count; ++b)
            menu.addItem (returnBase + fromBlock (b), moduleName (patch, b), true, m.from == fromBlock (b));
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(),
                        [safe = juce::Component::SafePointer<CableBand> (this), slot] (int picked)
    {
        if (safe == nullptr || picked <= 0)
            return;
        if (picked >= secondBase)
            safe->processor.setSecond (slot, (Route) (picked - secondBase));
        else if (picked >= returnBase)
            safe->processor.setReturn (slot, (Route) (picked - returnBase));
        else
            safe->processor.setInput (slot, (Route) (picked - inputBase));
    });
}

//==============================================================================

AddTile::AddTile (Processor& p)
    : processor (p),
      add (Icon::Plus, "Add a block to the end of the chain")
{
    add.onClick = [this, safe = juce::Component::SafePointer<AddTile> (this)]
    {
        // Grouped by what they do to the sound, so nine names are quick to scan.
        struct Group { const char* name; std::initializer_list<Block> blocks; };
        const Group groups[] {
            { "RHYTHM", { Block::Cuts, Block::Roll, Block::Code, Block::Rewind } },
            { "PITCH AND TIME", { Block::Slow, Block::Dive, Block::Delay, Block::Feedback, Block::Spiral } },
            { "DAMAGE", { Block::Databend, Block::Distortion } },
            { "TONE", { Block::Grains, Block::Spectral, Block::Sieve, Block::Metal } },
            { "LEVEL AND SPACE", { Block::Vca, Block::Boost, Block::Ott, Block::Split } },
            { "TWO SOUNDS", { Block::Switch, Block::Mix } },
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
}

void AddTile::refresh (const Patch& patch)
{
    full = patch.count >= maxModules;
    add.setEnabled (! full);
    add.setTooltip (full ? "The chain is full. Remove a block to add another." : "Add a block to the end of the chain");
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
}

} // namespace toil
