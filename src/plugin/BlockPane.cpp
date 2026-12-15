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

namespace
{
// What each switch does, for its tooltip.
juce::String switchTip (Block type, int which)
{
    switch (type)
    {
        case Block::Cuts:  return "Keep the cuts on the beat";
        case Block::Vca:   return "Silence this block";
        case Block::Delay:
            return which == 0 ? "Time in notes, on the beat"
                 : which == 1 ? "Echoes bounce from side to side"
                              : "Changing the time bends the pitch, like tape, instead of crossfading";
        case Block::Slow:  return "Keep the pitch while slowing down. Off slows like tape, pitch and all.";
        case Block::Databend: case Block::Grains: case Block::Spectral: case Block::Metal: case Block::Distortion:
            break;
    }
    return {};
}
}

//==============================================================================

BlockPane::Bar::Bar (BlockPane& p) : pane (p)
{
    setTitle (juce::String (infoOf (p.kind).name) + " on or off");
    setTooltip ("Click to turn on or off. Drag to move it along the chain.");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void BlockPane::Bar::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.fillAll (p.raised);
    g.setColour (p.line);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    const juce::Rectangle<int> marker (10, (getHeight() - 8) / 2, 8, 8);
    g.setColour (pane.on ? p.block[(size_t) pane.kind] : p.faint);
    if (pane.on)
        g.fillRect (marker);
    else
        g.drawRect (marker);
    g.setColour (pane.on || isMouseOver() ? p.text : p.dim);
    g.setFont (labelFont());
    g.drawText (pane.name.toUpperCase(), 26, 0, getWidth() - 30 - 24, getHeight(), juce::Justification::centredLeft);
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
        pane.processor.setModuleOn (pane.index, ! pane.on);
        return;
    }
    lifted = false;
    if (pane.onDrop)
        pane.onDrop();
}

//==============================================================================

int BlockPane::widthFor (Block type)
{
    const auto cellsNeeded = infoOf (type).knobCount + (switchCount (type) > 0 ? 1 : 0);
    return cellsNeeded > 6 ? wide : narrow;
}

int BlockPane::columns() const { return widthFor (kind) == wide ? 3 : 2; }

BlockPane::BlockPane (Processor& p, int slot, Block type)
    : processor (p), index (slot), kind (type), name (infoOf (type).name), bar (*this),
      remove (Icon::Cross, "Remove this block"),
      dice (Icon::Dice, "Randomize this block only"),
      lock (Icon::Unlocked, "Lock this block, so Random leaves it alone")
{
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
    addAndMakeVisible (dice);
    lock.onClick = [this] { processor.setModuleLocked (index, ! processor.locks().module[(size_t) index]); };
    addAndMakeVisible (lock);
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
        bar.repaint();
        repaint();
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
    showLock (lock, processor.locks().module[(size_t) index], "this block");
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
    auto top = area.removeFromTop (barHeight - 1);
    remove.setBounds (top.removeFromRight (barHeight - 1).reduced (6));
    bar.setBounds (top);
    auto foot = getLocalBounds().removeFromBottom (footHeight).reduced (8, 6);
    dice.setBounds (foot.removeFromLeft (28));
    lock.setBounds (foot.removeFromRight (28));

    const auto across = columns();
    const auto cellWidth = getWidth() / across;
    const auto cellAt = [&] (int i)
    {
        return juce::Rectangle<int> ((i % across) * cellWidth, barHeight + (i / across) * cellHeight, cellWidth, cellHeight);
    };
    for (size_t i = 0; i < cells.size(); ++i)
    {
        auto cell = cellAt ((int) i).reduced (2, 4);
        cells[i].chip->setBounds (cell.removeFromBottom (17));
        cells[i].dial->setBounds (cell);
    }

    // The switches share the cell after the knobs, stacked.
    if (! switches.empty())
    {
        const auto cell = cellAt ((int) cells.size()).reduced (columns() == 3 ? 3 : 10, 6);
        const auto each = juce::jmin (28, (cell.getHeight() - 4 * ((int) switches.size() - 1)) / (int) switches.size());
        auto y = cell.getCentreY() - ((int) switches.size() * (each + 4) - 4) / 2;
        for (auto& button : switches)
        {
            button->setBounds (cell.getX(), y, cell.getWidth(), each);
            y += each + 4;
        }
    }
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
            { "TIME", { Block::Cuts, Block::Delay, Block::Slow } },
            { "DAMAGE", { Block::Databend, Block::Distortion } },
            { "TEXTURE", { Block::Grains, Block::Spectral, Block::Metal } },
            { "LEVEL", { Block::Vca } },
        };
        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        for (const auto& group : groups)
        {
            menu.addSectionHeader (group.name);
            for (const auto type : group.blocks)
                menu.addItem ((int) type + 1, infoOf (type).name, ! full);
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
    lock.setBounds (getLocalBounds().removeFromBottom (BlockPane::footHeight).withSizeKeepingCentre (28, 24));
}

} // namespace toil
