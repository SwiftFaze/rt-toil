#include "LfoPane.h"

namespace toil
{

LfoPane::View::View (LfoPane& p) : pane (p)
{
    if (! pane.isLevel())
    {
        setTooltip ("Click to pick the shape");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    else
    {
        setTooltip ("The loudness of what goes in, as Level sees it");
    }
}

void LfoPane::View::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto area = getLocalBounds().toFloat();
    g.fillAll (p.sunk);
    const auto top = area.getY() + 20.0f, bottom = area.getBottom() - 6.0f;
    const auto mid = (top + bottom) * 0.5f, reach = (bottom - top) * 0.5f;

    g.setFont (labelFont());
    if (pane.isLevel())
    {
        const auto width = area.getWidth() / (float) history.size();
        g.setColour (p.dim);
        for (size_t i = 0; i < history.size(); ++i)
        {
            const auto v = history[(written + i) % history.size()];
            const auto h = juce::jmax (1.0f, v * (bottom - top));
            g.fillRect ((float) i * width, bottom - h, width + 0.5f, h);
        }
        g.setColour (p.red);
        g.fillRect (area.getRight() - 3.0f, bottom - pane.live * (bottom - top), 3.0f, juce::jmax (1.0f, pane.live * (bottom - top)));
        g.setColour (p.dim);
        g.drawText ("LOUDNESS", area.reduced (8.0f, 4.0f).withHeight (14.0f), juce::Justification::centredLeft);
    }
    else
    {
        // Two cycles: one and a half gone by, half still to come.
        const auto& lfo = pane.patch.lfo[(size_t) pane.index];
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
        g.setColour (p.red);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ now, yOf (pane.live) }));

        g.setColour (isMouseOver() ? p.text : p.dim);
        const auto label = area.reduced (8.0f, 4.0f).withHeight (14.0f);
        g.drawText (shapeNames[(int) lfo.shape].toUpperCase() + juce::String::fromUTF8 (" \xe2\x96\xbe"), label, juce::Justification::centredLeft);
        g.drawText (lfoRateText (lfo).toUpperCase(), label, juce::Justification::centredRight);
    }
    g.setColour (isMouseOver() && ! pane.isLevel() ? p.lineStrong : p.line);
    g.drawRect (getLocalBounds());
}

void LfoPane::View::mouseUp (const juce::MouseEvent&)
{
    if (! pane.isLevel())
        pane.showShapes();
}

//==============================================================================

LfoPane::LfoPane (Processor& p, int i)
    : processor (p), index (i), view (*this),
      dice (Icon::Dice, i == numLfos ? juce::String ("Random for Level only") : "Random for LFO " + juce::String (i + 1) + " only"),
      lock (Icon::Unlocked, "Lock, so Random leaves this alone")
{
    addAndMakeVisible (view);
    if (isLevel())
    {
        addDial ("Attack", LevelFollow().attack, [this] (float v) { changeLevel ([v] (LevelFollow& l) { l.attack = v; }); })
            .valueText = [this] { return attackText ((float) dials[0]->getValue()); };
        addDial ("Release", LevelFollow().release, [this] (float v) { changeLevel ([v] (LevelFollow& l) { l.release = v; }); })
            .valueText = [this] { return releaseText ((float) dials[1]->getValue()); };
    }
    else
    {
        addDial ("Rate", 0.5f, [this] (float v) { changeLfo ([v] (Lfo& l) { l.rate = v; }); })
            .valueText = [this]
        {
            auto lfo = patch.lfo[(size_t) index];
            lfo.rate = (float) dials[0]->getValue();
            return lfoRateText (lfo);
        };
        addDial ("Smooth", 0.0f, [this] (float v) { changeLfo ([v] (Lfo& l) { l.smooth = v; }); })
            .valueText = [this] { return juce::String (juce::roundToInt (dials[1]->getValue() * 100.0)) + " %"; };
        addDial ("Phase", 0.0f, [this] (float v) { changeLfo ([v] (Lfo& l) { l.phase = v; }); })
            .valueText = [this] { return juce::String (juce::roundToInt (dials[2]->getValue() * 360.0)) + juce::String::fromUTF8 ("\xc2\xb0"); };
        dials[1]->setTooltip ("Softens the edges of saws, squares and steps");
        dials[2]->setTooltip ("Where in its cycle it starts");

        sync = std::make_unique<OutlineButton> ("Sync", "Lock the rate to the beat");
        sync->onClick = [this]
        {
            const auto wanted = ! sync->getToggleState();
            changeLfo ([wanted] (Lfo& l) { l.sync = wanted; });
        };
        addAndMakeVisible (*sync);
    }

    dice.onClick = [this] { processor.rollOneLfo (index); };
    addAndMakeVisible (dice);
    lock.onClick = [this] { processor.setLfoLocked (index, ! processor.locks().lfo[(size_t) index]); };
    addAndMakeVisible (lock);
}

Dial& LfoPane::addDial (const juce::String& name, float initial, std::function<void (float)> changed)
{
    auto& dial = *dials.emplace_back (std::make_unique<Dial> (name));
    dial.setRange (0.0, 1.0);
    dial.setValue (initial, juce::dontSendNotification);
    dial.setDoubleClickReturnValue (true, initial);
    dial.onTouch = [this] { processor.keepRoll(); };
    dial.onValueChange = [&dial, changed] { changed ((float) dial.getValue()); };
    addAndMakeVisible (dial);
    return dial;
}

void LfoPane::changeLfo (const std::function<void (Lfo&)>& change)
{
    auto lfo = processor.shownPatch().lfo[(size_t) index];
    change (lfo);
    processor.setLfo (index, lfo);
}

void LfoPane::changeLevel (const std::function<void (LevelFollow&)>& change)
{
    auto level = processor.shownPatch().level;
    change (level);
    processor.setLevelFollow (level);
}

void LfoPane::showShapes()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    const auto current = (int) patch.lfo[(size_t) index].shape;
    const std::array<const char*, numShapes> what { "Sine", "Triangle", "Saw up", "Saw down", "Square",
                                                    "Steps, a new value each cycle", "Drift, glides between random values" };
    for (int s = 0; s < numShapes; ++s)
        menu.addItem (s + 1, what[(size_t) s], true, s == current);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (view), [safe = juce::Component::SafePointer<LfoPane> (this)] (int picked)
    {
        if (safe != nullptr && picked > 0)
            safe->changeLfo ([picked] (Lfo& l) { l.shape = (LfoShape) (picked - 1); });
    });
}

void LfoPane::refresh (const Patch& shown, const Movers::Sources& sources)
{
    patch = shown;
    const auto mover = isLevel() ? Mover::Level : lfoMover (index);
    live = sources[(size_t) mover];
    if (isLevel())
        view.history[view.written++ % view.history.size()] = live;
    else
        cycles = processor.display().shownLfoCycles (index);

    const auto count = (int) std::count (patch.mover.begin(), patch.mover.end(), mover);
    if (count != users)
    {
        users = count;
        repaint();
    }

    const auto values = isLevel() ? std::vector<float> { patch.level.attack, patch.level.release }
                                  : std::vector<float> { patch.lfo[(size_t) index].rate, patch.lfo[(size_t) index].smooth,
                                                         patch.lfo[(size_t) index].phase };
    for (size_t d = 0; d < dials.size(); ++d)
        if (! dials[d]->isMouseButtonDown() && std::abs (dials[d]->getValue() - values[d]) > 1.0e-6)
            dials[d]->setValue (values[d], juce::dontSendNotification);
    if (sync != nullptr)
        sync->setToggleState (patch.lfo[(size_t) index].sync, juce::dontSendNotification);

    const auto locked = processor.locks().lfo[(size_t) index];
    lock.setToggleState (locked, juce::dontSendNotification);
    lock.setIcon (locked ? Icon::Locked : Icon::Unlocked);
    view.repaint();
}

void LfoPane::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.ground);
    const auto bar = getLocalBounds().removeFromTop (barHeight);
    g.setColour (p.raised);
    g.fillRect (bar);
    g.setColour (p.line);
    g.fillRect (0, barHeight - 1, getWidth(), 1);
    g.fillRect (0, getHeight() - footHeight, getWidth(), 1);
    g.drawRect (getLocalBounds());

    // Filled while it moves at least one knob.
    const juce::Rectangle<int> marker (10, (barHeight - 8) / 2, 8, 8);
    g.setColour (users > 0 ? p.text : p.faint);
    if (users > 0)
        g.fillRect (marker);
    else
        g.drawRect (marker);
    g.setColour (users > 0 ? p.text : p.dim);
    g.setFont (labelFont());
    g.drawText (isLevel() ? juce::String ("LEVEL") : "LFO " + juce::String (index + 1), 26, 0, getWidth() - 30, barHeight, juce::Justification::centredLeft);

    g.setColour (p.dim);
    g.drawText (users == 0 ? juce::String ("UNUSED") : juce::String (users) + (users == 1 ? " KNOB" : " KNOBS"),
                getLocalBounds().removeFromBottom (footHeight), juce::Justification::centred);
}

void LfoPane::resized()
{
    auto foot = getLocalBounds().removeFromBottom (footHeight).reduced (8, 6);
    dice.setBounds (foot.removeFromLeft (28));
    lock.setBounds (foot.removeFromRight (28));

    view.setBounds (juce::Rectangle<int> (0, barHeight, getWidth(), cellHeight).reduced (8, 8));
    const auto cellWidth = getWidth() / 2;
    const auto cell = [&] (int i) { return juce::Rectangle<int> ((i % 2) * cellWidth, barHeight + (1 + i / 2) * cellHeight, cellWidth, cellHeight).reduced (2, 6); };
    for (size_t d = 0; d < dials.size(); ++d)
        dials[d]->setBounds (cell ((int) d));
    if (sync != nullptr)
        sync->setBounds (cell (3).withSizeKeepingCentre (64, 28));
}

} // namespace toil
