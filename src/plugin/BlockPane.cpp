#include "BlockPane.h"

#include <map>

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
    lock.setTooltip ((locked ? "Unlock " : "Lock ") + what + " from Random");
}

namespace
{
// What each switch does, for its tooltip.
juce::String switchTip (Block type, int which)
{
    switch (type)
    {
        case Block::Cuts:  return "Cuts on the beat";
        case Block::Vca:   return "Silence this block";
        case Block::Feedback: return "Time in note values";
        case Block::Roll:  return "Repeats after the first reversed";
        case Block::Switch: return "Flip on hits, not beats";
        case Block::Dive:  return "Dive on beats, not hits";
        case Block::Code:  return "Gate the hits, pass the rest";
        case Block::Delay:
            return which == 0 ? "Time in note values"
                 : which == 1 ? "Echoes bounce side to side"
                              : "Time changes bend the pitch";
        case Block::Slow:  return "Keep the pitch when slowing";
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
      fold (Icon::Minimise, "Minimise"),
      duplicate (Icon::Duplicate, "Duplicate")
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
    duplicate.onClick = [this] { processor.duplicateModule (index); };
    for (auto* button : { &dice, &lock, &reset, &fold, &duplicate })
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

std::optional<Knob> BlockPane::dropTarget() const
{
    for (const auto& cell : cells)
        if (cell.dial->isDropOver())
            return cell.knob;
    return std::nullopt;
}

void BlockPane::refresh (const Patch& patch, const Movers::Sources& movers)
{
    if (index >= patch.count)
        return;
    const auto& m = patch.module (index);
    duplicate.setEnabled (patch.count < maxModules);
    duplicate.setTooltip (patch.count < maxModules ? "Duplicate" : "Chain full");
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
    lock.setTooltip (locked ? "Unlock from Random" : "Lock from Random");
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
    for (auto* c : std::initializer_list<juce::Component*> { &remove, &dice, &lock, &reset, &duplicate })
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
    // The foot is raised like the title bar: a lid, a face and a base.
    g.setColour (p.raised);
    g.fillRect (0, getHeight() - footHeight, getWidth(), footHeight);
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
    foot.removeFromRight (2);
    duplicate.setBounds (icon (foot.removeFromRight (iconSize)));

    const auto across = columnsFor (kind);
    const auto cellAt = [&] (int i)
    {
        return juce::Rectangle<int> (edge + (i % across) * cellWidth, barHeight + edge / 2 + (i / across) * cellHeight, cellWidth, cellHeight);
    };
    for (size_t i = 0; i < cells.size(); ++i)
    {
        // 2px down, leaving a channel along the top of each row for the cables that turn in.
        cells[i].dial->setBounds (cellAt ((int) i).reduced (2, 2).translated (0, 2));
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

void CableBand::setView (juce::Range<int> visible)
{
    if (visible == view)
        return;
    view = visible;
    repaint();
}

std::vector<float> CableBand::crossings (float x) const
{
    std::vector<float> ys;
    for (const auto& cable : cables)
        for (size_t i = 1; i < cable.points.size(); ++i)
        {
            const auto a = cable.points[i - 1], b = cable.points[i];
            if (std::abs (a.y - b.y) < 0.01f && x > juce::jmin (a.x, b.x) && x < juce::jmax (a.x, b.x))
                ys.push_back (a.y);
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

void CableBand::setDimmed (bool dim)
{
    if (dim == dimmed)
        return;
    dimmed = dim;
    repaint();
}

void CableBand::setGrow (float g)
{
    if (g == grow)
        return;
    grow = g;
    repaint();
}

int CableBand::trackClashes() const
{
    int clashes = 0;
    for (size_t a = 0; a < cables.size(); ++a)
        for (size_t b = a + 1; b < cables.size(); ++b)
        {
            const auto& p = cables[a];
            const auto& q = cables[b];
            if (p.track < 0 || p.track != q.track || p.from == q.from)
                continue;
            const auto pLo = juce::jmin (p.points.front().x, p.points.back().x), pHi = juce::jmax (p.points.front().x, p.points.back().x);
            const auto qLo = juce::jmin (q.points.front().x, q.points.back().x), qHi = juce::jmax (q.points.front().x, q.points.back().x);
            clashes += pLo < qHi && qLo < pHi ? 1 : 0;
        }
    return clashes;
}

bool CableBand::anyLit() const
{
    return dragging || hoverCable >= 0 || (hover.has_value() && ! dragging);
}

int CableBand::hoveredOut() const
{
    if (dragging || ! hover.has_value())
        return -1;
    return hover->kind == Kind::Out ? hover->slot : hover->kind == Kind::Dry ? -2 : -1;
}

juce::Point<float> CableBand::centre (Jack jack) const
{
    const auto y = (float) jackY;
    const auto half = (float) jackSize * 0.5f + 2.0f; // a jack sits in the gap, just clear of its block
    switch (jack.kind)
    {
        case Kind::Dry: return { (float) lead * 0.5f, y };
        case Kind::In:
        case Kind::In2:
        case Kind::Rtn: return { (float) spans[(size_t) jack.slot].getStart() - half, y };
        case Kind::Out: return { (float) spans[(size_t) jack.slot].getEnd() + half, y };
        case Kind::Mix: return { (float) spans.back().getEnd() + (float) gap + (float) lead * 0.5f, y };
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

int CableBand::cableInto (int slot, float nearX) const
{
    auto best = -1;
    auto bestDistance = 1.0e9f;
    for (int i = 0; i < (int) cables.size(); ++i)
    {
        const auto& cable = cables[(size_t) i];
        if (! cable.removable || ! cable.to.isInput() || cable.to.slot != slot)
            continue;
        const auto d = std::abs (cable.landX - nearX);
        if (d < bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

std::optional<CableBand::Jack> CableBand::inputFor (const Patch& q, Jack source, int slot)
{
    if (slot < 0 || slot >= q.count || ! source.isSource())
        return std::nullopt;
    const auto& m = q.module (slot);
    const auto feedback = m.type == Block::Feedback;
    if (source.kind == Kind::Mix || (source.kind == Kind::Out && source.slot >= slot))
        return feedback ? std::optional<Jack> (Jack { Kind::Rtn, slot }) : std::nullopt; // only a return comes back
    if (hasSecondInput (m.type))
    {
        // Its second sound, unless the cable already is that: then its input.
        const auto route = source.kind == Kind::Dry ? dryInput : fromBlock (source.slot);
        const auto second = m.second == previousBlock ? (slot == 0 ? dryInput : fromBlock (slot - 1)) : m.second;
        if (route != second)
            return Jack { Kind::In2, slot };
    }
    return Jack { Kind::In, slot };
}

void CableBand::plugInto (Patch& q, Jack source, Jack input)
{
    if (input.slot < 0 || input.slot >= q.count)
        return;
    auto& m = q.module (input.slot);
    const auto s = input.slot;
    if (input.kind == Kind::In)
        m.input = source.kind == Kind::Dry ? (s == 0 ? previousBlock : dryInput)
                : source.slot == s - 1 ? previousBlock : fromBlock (source.slot);
    else if (input.kind == Kind::In2)
        m.second = source.kind == Kind::Dry ? dryInput : fromBlock (source.slot);
    else if (input.kind == Kind::Rtn)
        m.from = source.kind == Kind::Mix ? chainEnd : fromBlock (source.slot);
}

void CableBand::unplugFrom (Patch& q, Jack input)
{
    if (input.slot < 0 || input.slot >= q.count)
        return;
    auto& m = q.module (input.slot);
    if (input.kind == Kind::In)
        m.input = previousBlock;
    else if (input.kind == Kind::In2)
        m.second = dryInput;
    else if (input.kind == Kind::Rtn)
        m.from = chainEnd;
}

Patch CableBand::base() const
{
    auto q = patch;
    if (liftFrom >= 0)
        moveModule (q, liftFrom, liftTo);
    if (dragging && pickedUp.has_value())
        unplugFrom (q, *pickedUp);
    return q;
}

// Every cable of the patch as drawn: the plain chain as short links between neighbours,
// everything else up into the sound tracks and down onto its jack, unused outputs running
// on to OUT, returns dashed.
void CableBand::rebuild()
{
    drawn = base();
    if (dragging && previewFrom.has_value() && preview.has_value())
        plugInto (drawn, *previewFrom, *preview);
    cables.clear();
    if (drawn.count == 0 || spans.size() < (size_t) drawn.count)
    {
        repaint();
        return;
    }

    std::vector<bool> taken ((size_t) drawn.count, false);
    const auto add = [&] (Jack from, Jack to, int tone, bool dashed, bool removable, bool straight)
    {
        Cable cable;
        cable.from = from;
        cable.to = to;
        cable.tone = tone;
        cable.dashed = dashed;
        cable.removable = removable;
        cable.track = straight ? -1 : 0;
        cables.push_back (cable);
    };
    for (int s = 0; s < drawn.count; ++s)
    {
        const auto& m = drawn.module (s);
        const Jack to { Kind::In, s };
        if (m.input == previousBlock)
        {
            add (s == 0 ? Jack { Kind::Dry, -1 } : Jack { Kind::Out, s - 1 }, to, Cable::plain, false, false, true);
            if (s > 0)
                taken[(size_t) s - 1] = true;
        }
        else if (m.input == dryInput)
        {
            add ({ Kind::Dry, -1 }, to, Cable::dry, false, true, false);
        }
        else
        {
            const auto b = blockOf (m.input);
            taken[(size_t) b] = true;
            add ({ Kind::Out, b }, to, b, false, true, false);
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
            add ({ Kind::Out, b }, to, b, false, true, false);
        }
        else
        {
            add ({ Kind::Dry, -1 }, to, Cable::dry, false, false, false);
        }
    }
    const Jack mix { Kind::Mix, -1 };
    for (int s = 0; s < drawn.count; ++s)
        if (! taken[(size_t) s])
        {
            const auto last = s == drawn.count - 1;
            add ({ Kind::Out, s }, mix, last ? Cable::plain : s, false, false, last);
        }
    for (int s = 0; s < drawn.count; ++s)
    {
        const auto& m = drawn.module (s);
        if (m.type != Block::Feedback)
            continue;
        const auto b = blockOf (m.from);
        add (b < 0 ? mix : Jack { Kind::Out, b }, { Kind::Rtn, s }, b < 0 ? Cable::faint : b, true, b >= 0, false);
    }

    // A track each, shortest runs lowest: a run shares a track only with runs from the same
    // jack, or that don't overlap it.
    struct Run { size_t cable; float lo, hi; };
    std::vector<Run> runs;
    for (size_t i = 0; i < cables.size(); ++i)
        if (cables[i].track >= 0)
        {
            const auto a = centre (cables[i].from).x, b = centre (cables[i].to).x;
            runs.push_back ({ i, juce::jmin (a, b), juce::jmax (a, b) });
        }
    std::stable_sort (runs.begin(), runs.end(), [] (const Run& a, const Run& b) { return a.hi - a.lo < b.hi - b.lo; });
    std::vector<std::vector<Run>> tracks;
    for (const auto& run : runs)
    {
        size_t k = 0;
        for (; k < tracks.size(); ++k)
            if (std::none_of (tracks[k].begin(), tracks[k].end(), [&] (const Run& t)
                    { return cables[t.cable].from != cables[run.cable].from && t.lo < run.hi + 6.0f && run.lo < t.hi + 6.0f; }))
                break;
        if (k == tracks.size())
            tracks.emplace_back();
        tracks[k].push_back (run);
        cables[run.cable].track = (int) k;
    }
    const auto pitch = tracks.size() <= 4 ? 4.0f : (float) (soundFloor - 4) / (float) (tracks.size() - 1);
    const auto trackY = [&] (int k) { return (float) (modFloor + soundFloor + 6) - pitch * (float) k; };

    // Cables onto one jack land side by side: from the left, the lower track further left;
    // from the right, the other way round. So no two of them cross.
    std::map<int, std::vector<size_t>> landing; // by IN jack slot, -1 for OUT
    for (size_t i = 0; i < cables.size(); ++i)
    {
        auto& cable = cables[i];
        cable.landX = centre (cable.to).x;
        if (cable.track >= 0)
            landing[cable.to.isInput() ? cable.to.slot : -1].push_back (i);
    }
    for (auto& [slot, onto] : landing)
    {
        juce::ignoreUnused (slot);
        std::vector<size_t> left, right;
        for (const auto i : onto)
            (centre (cables[i].from).x <= centre (cables[i].to).x ? left : right).push_back (i);
        std::sort (left.begin(), left.end(), [&] (size_t a, size_t b) { return cables[a].track < cables[b].track; });
        std::sort (right.begin(), right.end(), [&] (size_t a, size_t b) { return cables[a].track > cables[b].track; });
        left.insert (left.end(), right.begin(), right.end());
        const auto n = (float) left.size();
        const auto step = left.size() <= 2 ? 6.0f : 8.0f / (n - 1.0f);
        for (size_t k = 0; k < left.size(); ++k)
            cables[left[k]].landX += ((float) k - (n - 1.0f) * 0.5f) * step;
    }

    const auto top = (float) jackY - (float) jackSize * 0.5f;
    for (auto& cable : cables)
    {
        const auto a = centre (cable.from), b = centre (cable.to);
        if (cable.track < 0)
            cable.points = { { a.x + 5.0f, a.y }, { b.x - 5.0f, b.y } };
        else
        {
            const auto y = trackY (cable.track);
            cable.points = { { a.x, top }, { a.x, y }, { cable.landX, y }, { cable.landX, top } };
        }
        cable.path = cablePath (cable.points);
    }
    // A way down breaks where another jack's cable runs across it.
    for (auto& cable : cables)
        for (size_t i = 1; i < cable.points.size(); ++i)
        {
            const auto p0 = cable.points[i - 1], p1 = cable.points[i];
            if (std::abs (p0.x - p1.x) > 0.01f)
                continue;
            const auto low = juce::jmin (p0.y, p1.y), high = juce::jmax (p0.y, p1.y);
            for (const auto& other : cables)
            {
                if (other.from == cable.from)
                    continue;
                for (size_t j = 1; j < other.points.size(); ++j)
                {
                    const auto q0 = other.points[j - 1], q1 = other.points[j];
                    if (std::abs (q0.y - q1.y) < 0.01f && p0.x > juce::jmin (q0.x, q1.x) + 1.0f && p0.x < juce::jmax (q0.x, q1.x) - 1.0f
                        && q0.y > low + 1.0f && q0.y < high - 1.0f)
                        cable.gaps.push_back ({ p0.x, q0.y });
                }
            }
        }
    if (selected >= (int) cables.size())
        selected = -1;
    repaint();
}

bool CableBand::lights (const Cable& cable) const
{
    if (dragging)
        return preview.has_value() && previewFrom.has_value() && cable.from == *previewFrom && cable.to == *preview;
    if (hoverCable >= 0 && hoverCable < (int) cables.size() && &cables[(size_t) hoverCable] == &cable)
        return true;
    if (! hover.has_value())
        return false;
    switch (hover->kind)
    {
        case Kind::In:  return cable.to.isInput() && cable.to.slot == hover->slot;
        case Kind::Out: return cable.from == *hover;
        case Kind::Dry: return cable.from.kind == Kind::Dry;
        case Kind::Mix: return cable.to.kind == Kind::Mix || cable.from.kind == Kind::Mix;
        case Kind::In2:
        case Kind::Rtn: break;
    }
    return false;
}

void CableBand::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    if (drawn.count == 0 || spans.size() < (size_t) drawn.count)
        return;

    const auto fade = dimmed || anyLit();
    const auto colourOf = [&] (const Cable& cable)
    {
        return cable.tone >= 0 ? p.block[(size_t) drawn.module (cable.tone).type]
             : cable.tone == Cable::dry ? p.text : cable.tone == Cable::faint ? p.dim : p.lineStrong;
    };
    for (const auto pass : { false, true }) // the lit ones on top
        for (int i = 0; i < (int) cables.size(); ++i)
        {
            const auto& cable = cables[(size_t) i];
            const auto lit = lights (cable);
            if (lit != pass)
                continue;
            const auto width = i == selected ? 3.0f : lit ? 2.75f : 2.0f;
            g.setColour (colourOf (cable).withMultipliedAlpha (fade && ! lit ? 0.22f : 1.0f));
            const juce::Graphics::ScopedSaveState saved (g);
            for (const auto at : cable.gaps)
                g.excludeClipRegion (juce::Rectangle<float> (6.0f, 6.0f).withCentre (at).getSmallestIntegerContainer());
            if (cable.dashed)
            {
                juce::Path dashes;
                const float pattern[] { 4.0f, 3.0f };
                juce::PathStrokeType (width).createDashedStroke (dashes, cable.path, pattern, 2);
                if (grow < 1.0f)
                    g.setOpacity (grow);
                g.fillPath (dashes);
            }
            else if (grow < 1.0f)
            {
                // Drawn in from its source: one dash as long as the cable has grown.
                juce::Path part;
                const float pattern[] { juce::jmax (0.01f, cable.path.getLength() * grow), cable.path.getLength() + 1.0f };
                juce::PathStrokeType (width).createDashedStroke (part, cable.path, pattern, 2);
                g.fillPath (part);
            }
            else
            {
                g.strokePath (cable.path, juce::PathStrokeType (width));
            }
        }

    // A cable running out of view ends at the edge in an arrowhead.
    if (! view.isEmpty())
        for (const auto& cable : cables)
        {
            g.setColour (colourOf (cable).withMultipliedAlpha (fade && ! lights (cable) ? 0.22f : 1.0f));
            for (size_t i = 1; i < cable.points.size(); ++i)
            {
                const auto a = cable.points[i - 1], b = cable.points[i];
                if (std::abs (a.y - b.y) > 0.01f)
                    continue;
                const auto lo = juce::jmin (a.x, b.x), hi = juce::jmax (a.x, b.x);
                for (const auto edge : { view.getStart() + 1, view.getEnd() - 1 })
                {
                    const auto out = edge < view.getStart() + 2 ? -1.0f : 1.0f;
                    if (lo < (float) edge && hi > (float) edge)
                    {
                        juce::Path arrow;
                        arrow.addTriangle ((float) edge - out * 7.0f, a.y - 4.0f, (float) edge, a.y, (float) edge - out * 7.0f, a.y + 4.0f);
                        g.fillPath (arrow);
                    }
                }
            }
        }

    g.setFont (labelFont().withHeight (9.0f));
    g.setColour (p.dim);
    const auto dry = centre ({ Kind::Dry, -1 }), mix = centre ({ Kind::Mix, -1 });
    // Under their jacks: cables leave and land from above.
    g.drawText ("IN", juce::Rectangle<float> (dry.x - 14.0f, (float) jackY + 8.0f, 28.0f, 12.0f), juce::Justification::centred);
    g.drawText ("OUT", juce::Rectangle<float> (mix.x - 14.0f, (float) jackY + 8.0f, 28.0f, 12.0f), juce::Justification::centred);

    // The jacks: outlined in the colour of what they carry, filled under the mouse, and cyan
    // on the block being moved. While a cable is in the hand, every jack it could go to has
    // a dashed cyan outline, solid under the mouse.
    const auto lifting = liftFrom >= 0;
    const auto selectedCable = selected >= 0 ? &cables[(size_t) selected] : nullptr;
    for (const auto& jack : jacks())
    {
        const auto c = centre (jack);
        const auto box = juce::Rectangle<float> ((float) jackSize, (float) jackSize).withCentre (c);
        const auto moving = lifting && jack.slot == liftTo && (jack.kind == Kind::In || jack.kind == Kind::Out);
        const auto end = selectedCable != nullptr && (selectedCable->from == jack || (selectedCable->to.slot == jack.slot && selectedCable->to.isInput() == jack.isInput()));
        const auto edge = jack.slot < 0 ? p.text
                        : p.block[(size_t) drawn.module (jack.slot).type].withMultipliedAlpha (drawn.module (jack.slot).on ? 1.0f : 0.45f);
        g.setColour (moving ? p.cyan : hover.has_value() && *hover == jack && ! dragging ? p.text : p.ground);
        g.fillRect (box);
        g.setColour (moving ? p.cyan : end ? p.text : edge);
        g.drawRect (box, end ? 2.0f : 1.5f);
        if (dragging && dragSource.has_value() && jack != *dragSource && accepts (*dragSource, jack))
        {
            const auto over = hover.has_value() && *hover == jack;
            const auto ring = box.expanded (4.0f);
            g.setColour (p.cyan);
            if (over)
                g.drawRect (ring, 2.0f);
            else
            {
                juce::Path outline, dashes;
                outline.addRectangle (ring);
                const float pattern[] { 3.0f, 2.0f };
                juce::PathStrokeType (1.25f).createDashedStroke (dashes, outline, pattern, 2);
                g.fillPath (dashes);
            }
        }
    }
    if (dragging && dragSource.has_value() && ! preview.has_value())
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
    if (dragging)
        return;
    hover.reset();
    hoverCable = -1;
    repaint();
}

void CableBand::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    dragSource.reset();
    pickedUp.reset();
    preview.reset();
    previewFrom.reset();
    const auto jack = jackAt (e.getPosition());
    if (jack.has_value())
    {
        if (e.mods.isPopupMenu())
        {
            if (jack->kind == Kind::In)
                showMenu (jack->slot);
            return;
        }
        // Grabbing an IN picks up the cable plugged in nearest the mouse; anywhere else
        // starts a new one.
        const auto plugged = jack->kind == Kind::In ? cableInto (jack->slot, (float) e.x) : -1;
        if (plugged >= 0)
        {
            pickedUp = cables[(size_t) plugged].to;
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
    preview.reset();
    previewFrom.reset();
    if (hover.has_value() && *hover != *dragSource && accepts (*dragSource, *hover))
    {
        const auto source = dragSource->isSource() ? *dragSource : *hover;
        const auto into = dragSource->isSource() ? hover->slot : dragSource->slot;
        preview = inputFor (base(), source, into);
        previewFrom = source;
    }
    rebuild();
}

void CableBand::mouseUp (const juce::MouseEvent&)
{
    const auto held = pickedUp;
    const auto wasDragging = dragging;
    const auto into = preview;
    const auto from = previewFrom;
    dragging = false;
    dragSource.reset();
    pickedUp.reset();
    preview.reset();
    previewFrom.reset();
    if (wasDragging)
    {
        const auto putBack = held.has_value() && into.has_value() && *into == *held;
        if (held.has_value() && ! putBack)
        {
            auto q = patch;
            unplugFrom (q, *held);
            const auto& m = q.module (held->slot);
            if (held->kind == Kind::In)
                processor.setInput (held->slot, m.input);
            else if (held->kind == Kind::In2)
                processor.setSecond (held->slot, m.second);
            else
                processor.setReturn (held->slot, m.from);
        }
        if (into.has_value() && from.has_value() && ! putBack)
            plug (*from, *into);
    }
    rebuild();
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

// Whether a cable can run between two jacks, dragged either way round: from the dry input,
// a block's OUT or the end of the chain, into a block that would take it.
bool CableBand::accepts (Jack a, Jack b) const
{
    if (a.isSource() == b.isSource())
        return false;
    const auto& source = a.isSource() ? a : b;
    const auto& target = a.isSource() ? b : a;
    return target.kind == Kind::In && inputFor (base(), source, target.slot).has_value();
}

// source plugged in as input: In, In2 or Rtn of a block.
void CableBand::plug (Jack source, Jack input)
{
    auto q = patch;
    plugInto (q, source, input);
    const auto& m = q.module (input.slot);
    if (input.kind == Kind::In)
        processor.setInput (input.slot, m.input);
    else if (input.kind == Kind::In2)
        processor.setSecond (input.slot, m.second);
    else if (input.kind == Kind::Rtn)
        processor.setReturn (input.slot, m.from);
}

// An IN always has a cable: pulled out, it goes back to the block before. A second sound
// goes back to the dry input, and a return to the end of the chain.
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
    if (const auto i = cableAt (at); i >= 0)
    {
        const auto& cable = cables[(size_t) i];
        return nameOf (cable.from) + " to " + nameOf (cable.to) + ". Double-click or Delete removes";
    }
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

void showAddBlockMenu (Processor& processor, juce::Component& target, int at)
{
    // Grouped by what they do to the sound, so the names are quick to scan.
    struct Group { const char* name; std::initializer_list<Block> blocks; };
    const Group groups[] {
        { "RHYTHM", { Block::Cuts, Block::Roll, Block::Code, Block::Rewind } },
        { "PITCH AND TIME", { Block::Slow, Block::Dive, Block::Delay, Block::Feedback, Block::Spiral } },
        { "DAMAGE", { Block::Databend, Block::Distortion } },
        { "TONE", { Block::Grains, Block::Spectral, Block::Sieve, Block::Metal } },
        { "LEVEL AND SPACE", { Block::Vca, Block::Boost, Block::Ott, Block::Split } },
        { "TWO SOUNDS", { Block::Switch, Block::Mix } },
    };
    const auto full = processor.shownPatch().count >= maxModules;
    juce::PopupMenu menu;
    menu.setLookAndFeel (&target.getLookAndFeel());
    for (const auto& group : groups)
    {
        menu.addSectionHeader (group.name);
        for (const auto type : group.blocks)
        {
            juce::PopupMenu::Item item (infoOf (type).name);
            item.setID ((int) type + 1).setEnabled (! full);
            menu.addItem (item);
        }
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
                        [&processor, at, safe = juce::Component::SafePointer<juce::Component> (&target)] (int picked)
    {
        if (safe != nullptr && picked > 0)
            processor.insertModule (Module ((Block) (picked - 1)), at);
    });
}

AddTile::AddTile (Processor& p)
    : processor (p),
      add (Icon::Plus, "Add block")
{
    add.onClick = [this] { showAddBlockMenu (processor, add, maxModules); };
    addAndMakeVisible (add);
}

void AddTile::refresh (const Patch& patch)
{
    full = patch.count >= maxModules;
    add.setEnabled (! full);
    add.setTooltip (full ? "Chain full" : "Add block");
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
