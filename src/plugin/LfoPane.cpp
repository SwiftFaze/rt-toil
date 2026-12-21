#include "LfoPane.h"

#include "BlockPane.h"

namespace toil
{

void switchSource (Processor& processor, int index)
{
    const auto now = processor.shownPatch();
    if (index >= now.sourceCount)
        return;
    auto source = now.source (index);
    if (source.kind == SourceKind::Envelope)
        source.envelope.on = ! source.envelope.on;
    else
        source.lfo.on = ! source.lfo.on;
    processor.setSource (index, source);
}

namespace
{
// The drawn handle: a ring with a cross through it, a source's output.
void drawGrip (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour)
{
    const auto c = r.getCentre();
    const auto radius = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
    g.setColour (colour);
    g.drawEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c), 1.5f);
    g.fillRect (juce::Rectangle<float> (radius * 1.2f, 1.5f).withCentre (c));
    g.fillRect (juce::Rectangle<float> (1.5f, radius * 1.2f).withCentre (c));
}
}

//==============================================================================

SourceTile::Grip::Grip (SourceTile& t) : tile (t)
{
    setTooltip ("Drag onto a knob");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void SourceTile::Grip::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto hot = isMouseOver() || dragging;
    if (hot)
    {
        g.setColour (p.cyan);
        g.drawRect (getLocalBounds());
    }
    drawGrip (g, getLocalBounds().toFloat().withSizeKeepingCentre (12.0f, 12.0f), hot ? p.cyan : p.dim);
}

void SourceTile::Grip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 4)
        return;
    auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this);
    if (container == nullptr)
        return;
    dragging = true;
    // What's in the hand: the source's name in a cyan box.
    const auto& p = paletteOf (*this);
    const auto text = tile.name.toUpperCase();
    const auto w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (labelFont(), text)) + 16;
    juce::Image image (juce::Image::ARGB, w, 20, true);
    {
        juce::Graphics g (image);
        g.fillAll (p.ground);
        g.setColour (p.cyan);
        g.drawRect (0, 0, w, 20, 1);
        g.setFont (labelFont());
        g.drawText (text, 0, 0, w, 20, juce::Justification::centred);
    }
    container->startDragging (sourceDragDescription (tile.index), this, juce::ScaledImage (image), false);
    repaint();
}

void SourceTile::Grip::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    repaint();
}

SourceTile::SourceTile (Processor& p, int i, SourceKind k)
    : processor (p), index (i), kind (k), grip (*this)
{
    setTooltip ("Click to edit");
    power.onClick = [this] { switchSource (processor, index); };
    addAndMakeVisible (power);
    addAndMakeVisible (grip);
}

void SourceTile::refresh (const Patch& shown, const Movers::Sources& sources, bool isPicked)
{
    if (index >= shown.sourceCount)
        return;
    patch = shown;
    name = sourceName (patch, index);
    live = sources.value[(size_t) moverOf (index)];
    if (! isEnvelope())
        cycles = processor.display().shownLfoCycles (index);
    picked = isPicked;
    const auto on = patch.source (index).isOn();
    power.show (on, {});
    power.setTooltip (on ? "Turn off" : "Turn on");
    repaint();
}

void SourceTile::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto on = index < patch.sourceCount && patch.source (index).isOn();
    g.fillAll (picked ? p.raised : p.ground);
    g.setColour (picked ? p.text : isMouseOver (true) ? p.lineStrong : p.line);
    g.drawRect (getLocalBounds());

    g.setFont (labelFont());
    g.setColour (on ? p.text : p.dim);
    g.drawFittedText (name.toUpperCase(), 22, 0, getWidth() - 24, 22, juce::Justification::centredLeft, 1, 0.8f);

    // The shape going by, or for an envelope how far it is open now.
    const auto view = juce::Rectangle<float> (6.0f, 24.0f, (float) getWidth() - 12.0f, (float) getHeight() - 24.0f - 28.0f);
    g.setColour (p.sunk);
    g.fillRect (view);
    if (index >= patch.sourceCount)
        return;
    if (isEnvelope())
    {
        const auto h = juce::jmax (1.0f, live * view.getHeight());
        g.setColour (on ? p.dim : p.line);
        g.fillRect (view.withTrimmedTop (view.getHeight() - h));
        return;
    }
    const auto& lfo = patch.source (index).lfo;
    const auto seed = lfoSeed (patch.number, index);
    const auto mid = view.getCentreY(), reach = view.getHeight() * 0.4f;
    juce::Path path;
    for (int x = 0; x <= (int) view.getWidth(); ++x)
    {
        const auto at = cycles - 1.0 + 1.5 * x / view.getWidth();
        const juce::Point<float> point { view.getX() + (float) x, mid - lfoShape (lfo.shape, at, lfo.smooth, seed) * reach };
        if (x == 0)
            path.startNewSubPath (point);
        else
            path.lineTo (point);
    }
    g.setColour (on ? p.text : p.dim);
    g.strokePath (path, juce::PathStrokeType (1.5f));
    if (on)
    {
        const auto nowX = view.getX() + view.getWidth() * (1.0f / 1.5f);
        g.setColour (p.red);
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ nowX, mid - lfoShape (lfo.shape, cycles, lfo.smooth, seed) * reach }));
    }
}

void SourceTile::resized()
{
    power.setBounds (2, 1, 20, 20);
    grip.setBounds (getLocalBounds().removeFromBottom (26).reduced (6, 3));
}

void SourceTile::mouseUp (const juce::MouseEvent& e)
{
    if (contains (e.getPosition()) && onPick)
        onPick (index);
}

//==============================================================================

LfoPane::View::View (LfoPane& p) : pane (p)
{
    if (! pane.isEnvelope())
    {
        setTooltip ("Shape");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    else
    {
        setTooltip ("Input level and threshold");
    }
}

void LfoPane::View::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto area = getLocalBounds().toFloat();
    g.fillAll (p.sunk);
    const auto top = area.getY() + 20.0f, bottom = area.getBottom() - 6.0f;
    const auto mid = (top + bottom) * 0.5f, reach = (bottom - top) * 0.5f;
    const auto label = area.reduced (8.0f, 4.0f).withHeight (14.0f);

    g.setFont (labelFont());
    if (pane.isEnvelope())
    {
        // Loudness that opens the gate is drawn solid, the rest faint.
        const auto threshold = pane.envelope().threshold;
        const auto step = area.getWidth() / (float) history.size();
        for (size_t i = 0; i < history.size(); ++i)
        {
            const auto v = history[(written + i) % history.size()];
            const auto h = juce::jmax (1.0f, v * (bottom - top));
            g.setColour (v >= threshold ? p.dim : p.line);
            g.fillRect ((float) i * step, bottom - h, step + 0.5f, h);
        }
        if (threshold > 0.0f)
        {
            g.setColour (p.text);
            g.fillRect (area.getX(), bottom - threshold * (bottom - top), area.getWidth(), 1.0f);
        }
        g.setColour (p.red);
        g.fillRect (area.getRight() - 3.0f, bottom - pane.live * (bottom - top), 3.0f, juce::jmax (1.0f, pane.live * (bottom - top)));
        g.setColour (p.dim);
        g.drawText ("THRESHOLD " + thresholdText (threshold).toUpperCase(), label, juce::Justification::centredLeft);
    }
    else
    {
        // Two cycles: one and a half gone by, half still to come.
        const auto& lfo = pane.lfo();
        const auto seed = lfoSeed (pane.patch.number, pane.index);
        const auto now = area.getX() + area.getWidth() * 0.75f;
        const auto yOf = [&] (float v) { return mid - v * reach; };
        juce::Path past, future;
        for (int x = 0; x <= (int) area.getWidth(); ++x)
        {
            const auto at = pane.cycles - 1.5 + 2.0 * x / area.getWidth();
            const juce::Point<float> point { area.getX() + (float) x, yOf (lfoShape (lfo.shape, at, lfo.smooth, seed)) };
            if (x == 0)
                past.startNewSubPath (point);
            else if (point.x <= now)
                past.lineTo (point);
            if (point.x <= now && point.x + 1.0f > now)
                future.startNewSubPath (point); // carries on from where the past ends
            else if (point.x > now)
                future.lineTo (point);
        }
        g.setColour (p.line);
        g.fillRect (area.getX(), mid, area.getWidth(), 1.0f);
        g.setColour (p.dim);
        g.strokePath (future, juce::PathStrokeType (1.5f));
        g.setColour (p.text);
        g.strokePath (past, juce::PathStrokeType (2.0f));
        if (lfo.on)
        {
            g.setColour (p.red);
            const auto shape = lfoShape (lfo.shape, pane.cycles, lfo.smooth, seed);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ now, yOf (shape) }));
        }

        g.setColour (isMouseOver() ? p.text : p.dim);
        // The shape's name, with a small drawn caret to say it opens a menu.
        const auto shapeName = shapeNames[(int) lfo.shape].toUpperCase();
        g.drawText (shapeName, label, juce::Justification::centredLeft);
        const auto caretX = label.getX() + juce::GlyphArrangement::getStringWidth (labelFont(), shapeName) + 6.0f;
        juce::Path caret;
        caret.addTriangle (caretX, label.getCentreY() - 2.0f, caretX + 7.0f, label.getCentreY() - 2.0f, caretX + 3.5f, label.getCentreY() + 2.0f);
        g.fillPath (caret);

        // The rate sits in the bottom corner, so long shape names have the top to themselves.
        const auto rate = lfoRateText (lfo).toUpperCase();
        const auto tag = area.reduced (1.0f).removeFromBottom (15.0f).removeFromRight (juce::GlyphArrangement::getStringWidth (labelFont(), rate) + 12.0f);
        g.setColour (p.sunk);
        g.fillRect (tag);
        g.setColour (p.dim);
        g.drawText (rate, tag.withTrimmedRight (4.0f), juce::Justification::centredRight);
    }
    g.setColour (isMouseOver() && ! pane.isEnvelope() ? p.lineStrong : p.line);
    g.drawRect (getLocalBounds());
}

void LfoPane::View::mouseUp (const juce::MouseEvent&)
{
    if (! pane.isEnvelope())
        pane.showShapes();
}

//==============================================================================

LfoPane::LfoPane (Processor& p, int i, SourceKind k)
    : processor (p), index (i), kind (k),
      remove (Icon::Cross, "Remove"),
      view (*this),
      dice (Icon::Dice, "Randomise"),
      lock (Icon::Unlocked, "Lock from Random"),
      duplicate (Icon::Duplicate, "Duplicate")
{
    power.onClick = [this] { switchSource (processor, index); };
    duplicate.onClick = [this]
    {
        const auto copy = processor.duplicateSource (index);
        if (copy >= 0 && onDuplicated)
            onDuplicated (copy);
    };
    addAndMakeVisible (duplicate);
    addAndMakeVisible (power);
    remove.onClick = [this] { processor.removeSource (index); };
    addAndMakeVisible (remove);
    addAndMakeVisible (view);
    if (isEnvelope())
    {
        const Envelope initial;
        addDial ("Attack", initial.attack, [this] (float v) { changeEnvelope ([v] (Envelope& e) { e.attack = v; }); })
            .valueText = [this] { return attackText ((float) dials[0]->getValue()); };
        addDial ("Release", initial.release, [this] (float v) { changeEnvelope ([v] (Envelope& e) { e.release = v; }); })
            .valueText = [this] { return releaseText ((float) dials[1]->getValue()); };
        addDial ("Threshold", initial.threshold, [this] (float v) { changeEnvelope ([v] (Envelope& e) { e.threshold = v; }); })
            .valueText = [this] { return thresholdText ((float) dials[2]->getValue()); };
    }
    else
    {
        addDial ("Rate", 0.5f, [this] (float v) { changeLfo ([v] (Lfo& l) { l.rate = v; }); })
            .valueText = [this]
        {
            auto shown = lfo();
            shown.rate = (float) dials[0]->getValue();
            return lfoRateText (shown);
        };
        addDial ("Smooth", 0.0f, [this] (float v) { changeLfo ([v] (Lfo& l) { l.smooth = v; }); })
            .valueText = [this] { return juce::String (juce::roundToInt (dials[1]->getValue() * 100.0)) + " %"; };
        addDial ("Phase", 0.0f, [this] (float v) { changeLfo ([v] (Lfo& l) { l.phase = v; }); })
            .valueText = [this] { return juce::String (juce::roundToInt (dials[2]->getValue() * 360.0)) + juce::String::fromUTF8 ("\xc2\xb0"); };

        sync = std::make_unique<OutlineButton> ("Sync", "Tempo sync");
        sync->onClick = [this]
        {
            const auto wanted = ! sync->getToggleState();
            changeLfo ([wanted] (Lfo& l) { l.sync = wanted; });
        };
        addAndMakeVisible (*sync);
    }

    dice.onClick = [this] { processor.rollOneSource (index); };
    addAndMakeVisible (dice);
    lock.onClick = [this] { processor.setSourceLocked (index, ! processor.locks().source[(size_t) index]); };
    addAndMakeVisible (lock);
}

Dial& LfoPane::addDial (const juce::String& label, float initial, std::function<void (float)> changed)
{
    auto& dial = *dials.emplace_back (std::make_unique<Dial> (label));
    dial.setRange (0.0, 1.0);
    dial.setValue (initial, juce::dontSendNotification);
    dial.setDoubleClickReturnValue (true, initial);
    dial.onTouch = [this] { processor.keepRoll(); };
    dial.onValueChange = [&dial, changed] { changed ((float) dial.getValue()); };
    addAndMakeVisible (dial);

    // Another LFO or envelope can move this setting, as it can any knob.
    const auto param = (int) dials.size() - 1;
    auto& chip = *chips.emplace_back (std::make_unique<MoverChip>());
    chip.setTitle (label + " movement");
    chip.onChange = [this, param] (Mover m, float amount) { processor.setSourceMover (index, param, m, amount); };
    chip.onCreate = [this] (SourceKind k) { return addSourceFor (processor, k); };
    addAndMakeVisible (chip);
    dial.chip = &chip;
    dial.ownSource = index;
    return dial;
}

void LfoPane::changeLfo (const std::function<void (Lfo&)>& change)
{
    const auto now = processor.shownPatch();
    if (index >= now.sourceCount)
        return;
    auto source = now.source (index);
    change (source.lfo);
    processor.setSource (index, source);
}

void LfoPane::changeEnvelope (const std::function<void (Envelope&)>& change)
{
    const auto now = processor.shownPatch();
    if (index >= now.sourceCount)
        return;
    auto source = now.source (index);
    change (source.envelope);
    processor.setSource (index, source);
}

void LfoPane::showShapes()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    const auto current = (int) lfo().shape;
    menu.addSectionHeader ("SHAPE");
    for (int s = 0; s < numShapes; ++s)
        menu.addItem (s + 1, shapeNames[s], true, s == current);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (view), [safe = juce::Component::SafePointer<LfoPane> (this)] (int picked)
    {
        if (safe != nullptr && picked > 0)
            safe->changeLfo ([picked] (Lfo& l) { l.shape = (LfoShape) (picked - 1); });
    });
}

void LfoPane::setLit (Mover m) { lit = m; }

void LfoPane::refresh (const Patch& shown, const Movers::Sources& sources)
{
    if (index >= shown.sourceCount)
        return;
    patch = shown;
    duplicate.setEnabled (shown.sourceCount < maxSources);
    duplicate.setTooltip (shown.sourceCount < maxSources ? "Duplicate" : "Full");
    live = sources.value[(size_t) mover()];
    if (isEnvelope())
        view.history[view.written++ % view.history.size()] = processor.display().shownLoudness (index);
    else
        cycles = processor.display().shownLfoCycles (index);
    const auto newName = sourceName (patch, index);
    if (newName != name)
    {
        name = newName;
        repaint();
    }
    power.show (isOn(), {});
    power.setTooltip (isOn() ? "Turn off" : "Turn on");

    const auto values = isEnvelope()
        ? std::vector<float> { envelope().attack, envelope().release, envelope().threshold }
        : std::vector<float> { lfo().rate, lfo().smooth, lfo().phase };
    const auto alpha = isOn() ? 1.0f : 0.45f;
    const auto& own = patch.source (index);
    const auto names = moverChoices (patch);
    for (size_t d = 0; d < dials.size(); ++d)
    {
        if (! dials[d]->isMouseButtonDown() && std::abs (dials[d]->getValue() - values[d]) > 1.0e-6)
            dials[d]->setValue (values[d], juce::dontSendNotification);
        dials[d]->setAlpha (alpha);
        const auto m = own.mover[d];
        const auto amount = own.amount[d];
        dials[d]->setMotion (knobSpan (values[d], m, amount, sources.unipolar[(size_t) m]),
                             movedValue (values[d], m, amount, sources), m != Mover::None && amount > 0.0f);
        dials[d]->setLit (lit != Mover::None && m == lit && amount > 0.0f);
        chips[d]->setNames (names);
        chips[d]->set (m, amount);
        chips[d]->setAlpha (alpha);
    }
    view.setAlpha (alpha);
    if (sync != nullptr)
    {
        sync->setToggleState (lfo().sync, juce::dontSendNotification);
        sync->setAlpha (alpha);
    }

    const auto locked = processor.locks().source[(size_t) index];
    lock.setToggleState (locked, juce::dontSendNotification);
    lock.setIcon (locked ? Icon::Locked : Icon::Unlocked);
    lock.setTooltip (locked ? "Unlock from Random" : "Lock from Random");
    view.repaint();
}

void LfoPane::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.ground);
    g.setColour (p.line);
    g.drawRect (getLocalBounds());
    g.setColour (p.raised);
    g.fillRect (1, 1, getWidth() - 2, barHeight - 1);
    g.setColour (p.line);
    g.fillRect (0, barHeight, getWidth(), 1);
    g.setColour (isOn() ? p.text : p.dim);
    g.setFont (labelFont());
    g.drawText (name.toUpperCase(), barHeight + 2, 0, 160, barHeight, juce::Justification::centredLeft);
}

void LfoPane::resized()
{
    constexpr int icon = 20;
    auto top = getLocalBounds().reduced (1).removeFromTop (barHeight - 1);
    power.setBounds (top.removeFromLeft (barHeight));
    const auto place = [&top, icon] (juce::Component& c, int w)
    {
        c.setBounds (top.removeFromRight (w).withSizeKeepingCentre (w, icon));
        top.removeFromRight (2);
    };
    top.removeFromRight (2);
    place (remove, icon);
    top.removeFromRight (6);
    place (duplicate, icon);
    top.removeFromRight (6);
    place (lock, icon);
    place (dice, icon);
    if (sync != nullptr)
    {
        top.removeFromRight (6);
        place (*sync, 56);
    }

    auto body = getLocalBounds().withTrimmedTop (barHeight + 1).reduced (8, 4);
    view.setBounds (body.removeFromLeft (viewWidth));
    body.removeFromLeft (8);
    for (size_t d = 0; d < dials.size(); ++d)
    {
        auto cell = body.removeFromLeft (cellWidth);
        chips[d]->setBounds (cell.removeFromBottom (14));
        dials[d]->setBounds (cell);
    }
}

//==============================================================================

AddSourceTile::AddSourceTile (Processor& p)
    : processor (p), add (Icon::Plus, "Add LFO or envelope")
{
    add.onClick = [this, safe = juce::Component::SafePointer<AddSourceTile> (this)]
    {
        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        menu.addSectionHeader ("ADD");
        menu.addItem (1, "LFO", ! full);
        menu.addItem (2, "Envelope", ! full);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (add), [safe] (int picked)
        {
            if (safe != nullptr && picked > 0)
                safe->processor.addSource (picked == 1 ? SourceKind::Lfo : SourceKind::Envelope);
        });
    };
    addAndMakeVisible (add);
}

void AddSourceTile::refresh (const Patch& patch)
{
    full = patch.sourceCount >= maxSources;
    add.setEnabled (! full);
    add.setTooltip (full ? "Full" : "Add LFO or envelope");
}

void AddSourceTile::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.setColour (p.line);
    g.drawRect (getLocalBounds());
}

void AddSourceTile::resized()
{
    add.setBounds (getLocalBounds().withSizeKeepingCentre (28, 28));
}

} // namespace toil
