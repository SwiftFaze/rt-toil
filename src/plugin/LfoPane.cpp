#include "LfoPane.h"

#include "BlockPane.h"

namespace toil
{

LfoPane::Bar::Bar (LfoPane& p) : pane (p)
{
    setTitle ((p.isEnvelope() ? juce::String ("Envelope ") : juce::String ("LFO ")) + juce::String (p.index + 1) + " on or off");
    setTooltip ("Click to turn on or off. Off leaves its knobs where they are set.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void LfoPane::Bar::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto on = pane.isOn();
    g.fillAll (p.raised);
    g.setColour (p.line);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    const juce::Rectangle<int> marker (10, (getHeight() - 8) / 2, 8, 8);
    g.setColour (on ? p.text : p.faint);
    if (on)
        g.fillRect (marker);
    else
        g.drawRect (marker);
    g.setColour (on || isMouseOver() ? p.text : p.dim);
    g.setFont (labelFont());
    g.drawText (pane.name.toUpperCase(), 26, 0, getWidth() - 30, getHeight(), juce::Justification::centredLeft);
}

void LfoPane::Bar::mouseUp (const juce::MouseEvent& e)
{
    if (! contains (e.getPosition()))
        return;
    if (pane.isEnvelope())
        pane.changeEnvelope ([] (Envelope& env) { env.on = ! env.on; });
    else
        pane.changeLfo ([] (Lfo& l) { l.on = ! l.on; });
}

//==============================================================================

LfoPane::Moves::Moves (LfoPane& p) : pane (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void LfoPane::Moves::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.setColour (isMouseOver() ? p.lineStrong : p.line);
    g.drawRect (getLocalBounds());
    g.setColour (isMouseOver() ? p.text : p.dim);
    g.setFont (labelFont());
    g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92") + juce::String ((int) pane.targets.size()), getLocalBounds(),
                juce::Justification::centred);
}

void LfoPane::Moves::mouseUp (const juce::MouseEvent& e)
{
    if (! contains (e.getPosition()) || pane.targets.empty())
        return;
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addSectionHeader ("MOVES");
    for (const auto& target : pane.targets)
        menu.addItem (juce::PopupMenu::Item (target.name).setEnabled (false)
                          .setColour (target.block >= 0 ? paletteOf (*this).block[(size_t) target.block] : paletteOf (*this).text));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

//==============================================================================

LfoPane::View::View (LfoPane& p) : pane (p)
{
    if (! pane.isEnvelope())
    {
        setTooltip ("Click to pick the shape");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    else
    {
        setTooltip ("The loudness of what goes in. Below the line the gate is shut and the envelope falls to zero.");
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
        g.drawText ("GATE " + thresholdText (threshold).toUpperCase(), label, juce::Justification::centredLeft);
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
    : processor (p), index (i), kind (k), bar (*this), moves (*this),
      remove (Icon::Cross, k == SourceKind::Envelope ? "Remove this envelope. What it moves stays where it is set."
                                                     : "Remove this LFO. What it moves stays where it is set."),
      view (*this),
      dice (Icon::Dice, k == SourceKind::Envelope ? juce::String ("Randomize this envelope only") : "Randomize this LFO only"),
      lock (Icon::Unlocked, "Lock this, so Random leaves it alone")
{
    addAndMakeVisible (bar);
    addChildComponent (moves);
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
        addDial ("Gate", initial.threshold, [this] (float v) { changeEnvelope ([v] (Envelope& e) { e.threshold = v; }); })
            .valueText = [this] { return thresholdText ((float) dials[2]->getValue()); };
        dials[2]->setTooltip ("How loud it has to get to open the gate, against the loudest lately. Turned down, the gate stays open.");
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
        dials[1]->setTooltip ("Softens the edges of saws, squares and sample & hold");
        dials[2]->setTooltip ("Where in its cycle it starts");

        sync = std::make_unique<OutlineButton> ("Sync", "Lock the rate to the beat");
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
    chip.setTooltip ("What moves the " + label.toLowerCase() + ". Click to choose another LFO or envelope, drag up or down to set how far.");
    chip.onChange = [this, param] (Mover m, float amount) { processor.setSourceMover (index, param, m, amount); };
    chip.onCreate = [this] (SourceKind k) { return addSourceFor (processor, k); };
    addAndMakeVisible (chip);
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

void LfoPane::refresh (const Patch& shown, const Movers::Sources& sources)
{
    if (index >= shown.sourceCount)
        return;
    const auto wasOn = isOn();
    patch = shown;
    live = sources.value[(size_t) mover()];
    if (isEnvelope())
        view.history[view.written++ % view.history.size()] = processor.display().shownLoudness (index);
    else
        cycles = processor.display().shownLfoCycles (index);
    const auto newName = sourceName (patch, index);
    if (newName != name)
    {
        name = newName;
        bar.repaint();
    }

    std::vector<Target> now;
    for (int slot = 0; slot < patch.count; ++slot)
    {
        const auto& m = patch.module (slot);
        for (int k = m.firstKnob(); k < m.firstKnob() + m.knobCount(); ++k)
            if (m.mover[(size_t) k] == mover() && m.amount[(size_t) k] > 0.0f)
                now.push_back ({ moduleName (patch, slot) + " " + knobInfo[(size_t) k].name, (int) m.type });
    }
    const std::pair<Global, const char*> globals[] { { Global::Mix, "Mix" }, { Global::MorphTime, "Morph time" },
                                                     { Global::KeepHits, "Keep hits" } };
    for (const auto& [which, label] : globals)
        if (processor.movement (which).mover == mover())
            now.push_back ({ label, -1 });
    for (int i = 0; i < patch.sourceCount; ++i)
    {
        const auto& s = patch.source (i);
        const auto params = s.kind == SourceKind::Lfo ? juce::StringArray { "Rate", "Smooth", "Phase" }
                                                      : juce::StringArray { "Attack", "Release", "Gate" };
        for (int p = 0; p < numSourceParams; ++p)
            if (s.mover[(size_t) p] == mover() && s.amount[(size_t) p] > 0.0f)
                now.push_back ({ sourceName (patch, i) + " " + params[p], -1 });
    }
    if (now != targets || wasOn != isOn())
    {
        targets = std::move (now);
        moves.setVisible (! targets.empty());
        moves.setTooltip ("Moves " + juce::String ((int) targets.size()) + (targets.size() == 1 ? " thing" : " things") + ". Click to see which.");
        moves.repaint();
        bar.repaint();
        repaint();
    }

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

    showLock (lock, processor.locks().source[(size_t) index], isEnvelope() ? "this envelope" : "this LFO");
    view.repaint();
}

void LfoPane::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.ground);
    g.setColour (p.line);
    g.fillRect (0, getHeight() - footHeight, getWidth(), 1);
    g.drawRect (getLocalBounds());
}

void LfoPane::resized()
{
    auto top = getLocalBounds().reduced (1).removeFromTop (barHeight - 1);
    remove.setBounds (top.removeFromRight (barHeight - 1).reduced (6));
    bar.setBounds (top);
    if (sync != nullptr)
    {
        sync->setBounds (getWidth() - 50 - (barHeight - 1), 4, 46, barHeight - 8);
        top.setRight (sync->getX() - 2);
    }
    moves.setBounds (top.removeFromRight (34).reduced (3, 4).translated (-2, 0));
    auto foot = getLocalBounds().removeFromBottom (footHeight).reduced (8, 6);
    dice.setBounds (foot.removeFromLeft (28));
    lock.setBounds (foot.removeFromRight (28));

    // The shape gets the room the knobs don't need.
    const auto knobsTop = getHeight() - footHeight - cellHeight;
    view.setBounds (juce::Rectangle<int> (0, barHeight, getWidth(), knobsTop - barHeight).reduced (8, 8));
    const auto third = getWidth() / 3;
    for (size_t d = 0; d < dials.size(); ++d)
    {
        auto cell = juce::Rectangle<int> ((int) d * third, knobsTop, third, cellHeight).reduced (1, 4);
        chips[d]->setBounds (cell.removeFromBottom (17).reduced (2, 0));
        dials[d]->setBounds (cell);
    }
}

//==============================================================================

AddSourceTile::AddSourceTile (Processor& p)
    : processor (p), add (Icon::Plus, "Add an LFO or an envelope")
{
    add.onClick = [this, safe = juce::Component::SafePointer<AddSourceTile> (this)]
    {
        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        menu.addSectionHeader ("ADD");
        juce::PopupMenu::Item lfoItem ("LFO");
        lfoItem.setID (1).setEnabled (! full);
        lfoItem.shortcutKeyDescription = "a repeating shape";
        menu.addItem (lfoItem);
        juce::PopupMenu::Item envelopeItem ("Envelope");
        envelopeItem.setID (2).setEnabled (! full);
        envelopeItem.shortcutKeyDescription = "follows the loudness";
        menu.addItem (envelopeItem);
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
    add.setTooltip (full ? "Eight is the most. Remove one to add another." : "Add an LFO or an envelope");
}

void AddSourceTile::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.setColour (p.line);
    g.drawRect (getLocalBounds());
    g.setColour (p.dim);
    g.setFont (labelFont());
    g.drawText (full ? "FULL" : "ADD", getLocalBounds().withTrimmedTop (LfoPane::barHeight + 44).withHeight (16), juce::Justification::centred);
}

void AddSourceTile::resized()
{
    add.setBounds (getLocalBounds().withTrimmedTop (LfoPane::barHeight).withHeight (44).withSizeKeepingCentre (36, 36));
}

} // namespace toil
