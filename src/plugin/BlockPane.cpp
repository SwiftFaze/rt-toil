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

BlockPane::Bar::Bar (BlockPane& p) : pane (p)
{
    setTitle (juce::String (blockInfo[(size_t) p.index].name) + " on or off");
    setTooltip ("Click to switch on or off, drag to change the order");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void BlockPane::Bar::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.raised);
    g.setColour (p.line);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    const juce::Rectangle<int> marker (10, (getHeight() - 8) / 2, 8, 8);
    g.setColour (pane.on ? p.block[(size_t) pane.index] : p.faint);
    if (pane.on)
        g.fillRect (marker);
    else
        g.drawRect (marker);
    g.setColour (pane.on || isMouseOver() ? p.text : p.dim);
    g.setFont (labelFont());
    g.drawText (juce::String (blockInfo[(size_t) pane.index].name).toUpperCase(), 26, 0, getWidth() - 30, getHeight(), juce::Justification::centredLeft);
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
    {
        const auto wanted = ! pane.on;
        pane.processor.keepRoll();
        setSwitch (pane.processor, blockParam (pane.index), wanted);
        return;
    }
    lifted = false;
    if (pane.onDrop)
        pane.onDrop();
}

BlockPane::BlockPane (Processor& p, int block)
    : processor (p), index (block), bar (*this),
      dice (Icon::Dice, juce::String ("Random for ") + blockInfo[(size_t) block].name + " only"),
      lock (Icon::Unlocked, "Lock, so Random leaves this block alone")
{
    addAndMakeVisible (bar);
    const auto& info = blockInfo[(size_t) block];
    for (int k = info.firstKnob; k < info.firstKnob + info.knobCount; ++k)
    {
        const auto& knob = knobInfo[(size_t) k];
        Cell cell;
        cell.dial = std::make_unique<Dial> (knob.name);
        auto& dial = *cell.dial;
        cell.attachment = std::make_unique<juce::SliderParameterAttachment> (*p.parameters().getParameter (knobParam (k)), dial);
        dial.bipolar = knob.bipolar;
        dial.setDoubleClickReturnValue (true, knob.initial);
        dial.onTouch = [this] { processor.keepRoll(); };
        dial.valueText = [&dial, k] { return knobText ((Knob) k, (float) dial.getValue()); };
        addAndMakeVisible (dial);

        cell.chip = std::make_unique<MoverChip>();
        cell.chip->setTitle (juce::String (knob.name) + " movement");
        cell.chip->onChange = [this, k] (Mover mover, float amount) { processor.setMover (k, mover, amount); };
        addAndMakeVisible (*cell.chip);
        cells.push_back (std::move (cell));
    }

    if ((Block) block == Block::Cuts)
    {
        sync = std::make_unique<OutlineButton> ("Sync", "Keep the cuts on the beat");
        sync->onClick = [this]
        {
            const auto wanted = ! sync->getToggleState();
            processor.keepRoll();
            setSwitch (processor, id::sync, wanted);
        };
        addAndMakeVisible (*sync);
    }

    dice.onClick = [this] { processor.rollOneBlock (index); };
    addAndMakeVisible (dice);
    lock.onClick = [this] { processor.setLocked (index, ! processor.locks().block[(size_t) index]); };
    addAndMakeVisible (lock);
}

void BlockPane::refresh (const Patch& patch, const Movers::Sources& movers, bool automated)
{
    if (on != patch.on[(size_t) index])
    {
        on = ! on;
        repaint();
    }
    const auto alpha = on ? 1.0f : 0.45f;
    for (size_t i = 0; i < cells.size(); ++i)
    {
        const auto k = (size_t) blockInfo[(size_t) index].firstKnob + i;
        const auto value = patch.value[k], amount = patch.amount[k];
        const auto mover = patch.mover[k];
        auto& dial = *cells[i].dial;
        if (automated && ! dial.isMouseButtonDown())
            dial.setValue (value, juce::dontSendNotification);
        dial.setMotion (knobSpan (value, mover, amount), on ? movedValue (value, mover, amount, movers) : value,
                        mover != Mover::None && amount > 0.0f);
        dial.setAlpha (alpha);
        cells[i].chip->set (mover, amount);
        cells[i].chip->setAlpha (alpha);
    }
    const auto locked = processor.locks().block[(size_t) index];
    lock.setToggleState (locked, juce::dontSendNotification);
    lock.setIcon (locked ? Icon::Locked : Icon::Unlocked);
    if (sync != nullptr)
        sync->setToggleState (patch.sync, juce::dontSendNotification);
}

void BlockPane::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.ground);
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
    bar.setBounds (area.removeFromTop (barHeight - 1));
    auto foot = getLocalBounds().removeFromBottom (footHeight).reduced (8, 6);
    dice.setBounds (foot.removeFromLeft (28));
    lock.setBounds (foot.removeFromRight (28));

    const auto cellWidth = getWidth() / 2;
    for (size_t i = 0; i < cells.size(); ++i)
    {
        auto cell = juce::Rectangle<int> ((int) (i % 2) * cellWidth, barHeight + (int) (i / 2) * cellHeight, cellWidth, cellHeight).reduced (2, 4);
        cells[i].chip->setBounds (cell.removeFromBottom (17));
        cells[i].dial->setBounds (cell);
    }
    if (sync != nullptr)
        sync->setBounds (juce::Rectangle<int> (cellWidth, barHeight + 2 * cellHeight, cellWidth, cellHeight - 17).withSizeKeepingCentre (64, 28));
}

} // namespace toil
