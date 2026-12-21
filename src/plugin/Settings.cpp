#include "Settings.h"

namespace toil
{

namespace
{
constexpr int pad = 12, rowHeight = 36, labelWidth = 128, buttonHeight = 28, iconSize = 20;

// In the order of the Add menu's groups, so a kind is where you'd look for it.
constexpr std::array<Block, numBlockTypes> kindOrder {
    Block::Cuts, Block::Roll, Block::Code, Block::Rewind,
    Block::Slow, Block::Dive, Block::Delay, Block::Feedback, Block::Spiral,
    Block::Databend, Block::Distortion,
    Block::Grains, Block::Spectral, Block::Sieve, Block::Metal,
    Block::Vca, Block::Boost, Block::Ott, Block::Split,
    Block::Switch, Block::Mix,
};

constexpr std::array<float, 3> movements { 0.5f, 1.0f, 2.0f };

int movementIndex (float movement)
{
    int best = 1;
    for (int i = 0; i < (int) movements.size(); ++i)
        if (std::abs (movements[(size_t) i] - movement) < std::abs (movements[(size_t) best] - movement))
            best = i;
    return best;
}

struct Areas
{
    juce::Rectangle<int> random, takes, kinds;
};

Areas areasOf (juce::Rectangle<int> page)
{
    auto inner = page.withTrimmedTop (frameBarHeight).reduced (pad);
    auto top = inner.removeFromTop (frameBarHeight + 8 + 4 * rowHeight + 8);
    inner.removeFromTop (pad);
    Areas a;
    a.random = top.removeFromLeft (560);
    top.removeFromLeft (pad);
    a.takes = top;
    a.kinds = inner.removeFromTop (frameBarHeight + 8 + 3 * (buttonHeight + 8) + 4);
    return a;
}

juce::Rectangle<int> body (juce::Rectangle<int> frame)
{
    return frame.withTrimmedTop (frameBarHeight + 8).reduced (pad, 0);
}
} // namespace

//==============================================================================

SettingsPage::Range::Range (int low, int high, const juce::String& what)
    : lowest (low), highest (high),
      lowerFrom (Icon::Minus, "Fewer at least"), raiseFrom (Icon::Plus, "More at least"),
      lowerTo (Icon::Minus, "Fewer at most"), raiseTo (Icon::Plus, "More at most")
{
    setTitle (what);
    lowerFrom.onClick = [this] { change (from - 1, to); };
    raiseFrom.onClick = [this] { change (from + 1, juce::jmax (to, from + 1)); };
    lowerTo.onClick = [this] { change (juce::jmin (from, to - 1), to - 1); };
    raiseTo.onClick = [this] { change (from, to + 1); };
    for (auto* b : { &lowerFrom, &raiseFrom, &lowerTo, &raiseTo })
        addAndMakeVisible (b);
}

void SettingsPage::Range::set (int low, int high)
{
    from = juce::jlimit (lowest, highest, low);
    to = juce::jlimit (from, highest, high);
    refresh();
}

void SettingsPage::Range::change (int newFrom, int newTo)
{
    if (newFrom < lowest || newTo > highest || newFrom > newTo)
        return;
    from = newFrom;
    to = newTo;
    refresh();
    if (onChange)
        onChange();
}

void SettingsPage::Range::refresh()
{
    lowerFrom.setEnabled (from > lowest);
    raiseFrom.setEnabled (from < highest);
    lowerTo.setEnabled (to > lowest);
    raiseTo.setEnabled (to < highest);
    repaint();
}

void SettingsPage::Range::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.setFont (labelFont());
    g.setColour (p.text);
    const auto value = [&] (const juce::Component& left, int n)
    {
        g.drawText (juce::String (n), left.getRight(), 0, 32, getHeight(), juce::Justification::centred, false);
    };
    value (lowerFrom, from);
    value (lowerTo, to);
    g.setColour (p.dim);
    g.drawText ("TO", raiseFrom.getRight(), 0, lowerTo.getX() - raiseFrom.getRight(), getHeight(), juce::Justification::centred, false);
}

void SettingsPage::Range::resized()
{
    auto r = getLocalBounds().withSizeKeepingCentre (getWidth(), iconSize);
    const auto place = [&r] (juce::Component& c, int skip)
    {
        c.setBounds (r.removeFromLeft (iconSize));
        r.removeFromLeft (skip);
    };
    place (lowerFrom, 32);
    place (raiseFrom, 40);
    place (lowerTo, 32);
    place (raiseTo, 0);
}

//==============================================================================

SettingsPage::KindToggle::KindToggle (Block b) : juce::Button (infoOf (b).name), type (b)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SettingsPage::KindToggle::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& p = paletteOf (*this);
    const auto on = getToggleState();
    auto r = getLocalBounds();
    g.setColour (over ? p.text : p.lineStrong);
    g.drawRect (r);
    const auto square = r.removeFromLeft (getHeight()).toFloat().withSizeKeepingCentre (10.0f, 10.0f);
    g.setColour (p.block[(size_t) type]);
    if (on)
        g.fillRect (square);
    else
        g.drawRect (square, 1.5f);
    g.setColour (on ? p.text : p.faint);
    g.setFont (labelFont());
    g.drawText (getName().toUpperCase(), r.withTrimmedRight (6), juce::Justification::centredLeft, false);
}

//==============================================================================

SettingsPage::SettingsPage (Processor& p)
    : processor (p),
      close (Icon::Cross, "Close (Esc)"),
      blocks (1, maxModules, "Blocks"),
      modulators (0, maxSources, "LFOs and envelopes"),
      movement ({ "Less", "Normal", "More" }, "Movement"),
      pickMorph ("Morph", "Random picks the morph"),
      pickTime ("Morph time", "Random picks the morph time"),
      defaults ("Defaults", "Put Random back as it came"),
      changeFolder ("Change", "Choose a folder for takes"),
      openFolder ("Open", "Open in Explorer")
{
    setWantsKeyboardFocus (true);
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);

    blocks.setTooltip ("How many blocks Random builds");
    modulators.setTooltip ("How many LFOs and envelopes Random brings");
    movement.setTooltip ("How many knobs Random moves");
    blocks.onChange = modulators.onChange = [this] { save(); };
    movement.onPick = [this] (int) { save(); };
    for (auto* c : std::initializer_list<juce::Component*> { &blocks, &modulators, &movement })
        addAndMakeVisible (c);

    pickMorph.onClick = [this]
    {
        pickMorph.setToggleState (! pickMorph.getToggleState(), juce::dontSendNotification);
        processor.library.setRollsMorph (pickMorph.getToggleState());
    };
    pickTime.onClick = [this]
    {
        pickTime.setToggleState (! pickTime.getToggleState(), juce::dontSendNotification);
        processor.library.setRollsMorphTime (pickTime.getToggleState());
    };
    defaults.onClick = [this]
    {
        processor.setRollSettings ({});
        processor.library.setRollsMorph (false);
        processor.library.setRollsMorphTime (false);
        show();
    };
    for (auto* b : { &pickMorph, &pickTime, &defaults })
        addAndMakeVisible (b);

    for (const auto type : kindOrder)
    {
        auto& toggle = *kinds.emplace_back (std::make_unique<KindToggle> (type));
        toggle.setTooltip ("Random may use " + juce::String (infoOf (type).name));
        toggle.onClick = [this, &toggle]
        {
            // Random needs at least one kind to build from.
            const auto anyOn = std::any_of (kinds.begin(), kinds.end(), [] (const auto& k) { return k->getToggleState(); });
            if (! anyOn)
                toggle.setToggleState (true, juce::dontSendNotification);
            save();
        };
        addAndMakeVisible (toggle);
    }

    changeFolder.onClick = [this]
    {
        const juce::Component::SafePointer<SettingsPage> safe (this);
        chooser = std::make_unique<juce::FileChooser> ("Choose a folder for takes", processor.library.takesFolder());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [safe] (const juce::FileChooser& c)
        {
            if (safe != nullptr && c.getResult().isDirectory())
            {
                safe->processor.library.setTakesFolder (c.getResult());
                safe->refreshTakes();
            }
        });
    };
    openFolder.onClick = [this] { processor.library.takesFolder().startAsProcess(); };
    addAndMakeVisible (changeFolder);
    addAndMakeVisible (openFolder);
}

void SettingsPage::show()
{
    const auto s = processor.rollSettings();
    blocks.set (s.minBlocks, s.maxBlocks);
    modulators.set (s.minModulators, s.maxModulators);
    movement.setSelected (movementIndex (s.movement));
    pickMorph.setToggleState (processor.library.rollsMorph(), juce::dontSendNotification);
    pickTime.setToggleState (processor.library.rollsMorphTime(), juce::dontSendNotification);
    for (auto& k : kinds)
        k->setToggleState (s.allowed[(size_t) k->type], juce::dontSendNotification);
    refreshTakes();
    setVisible (true);
    toFront (true);
    grabKeyboardFocus();
}

void SettingsPage::save()
{
    RollSettings s;
    s.minBlocks = blocks.low();
    s.maxBlocks = blocks.high();
    s.minModulators = modulators.low();
    s.maxModulators = modulators.high();
    s.movement = movements[(size_t) juce::jlimit (0, (int) movements.size() - 1, movement.getSelected())];
    for (const auto& k : kinds)
        s.allowed[(size_t) k->type] = k->getToggleState();
    processor.setRollSettings (s);
}

void SettingsPage::refreshTakes()
{
    takesPath = processor.library.takesFolder().getFullPathName();
    repaint();
}

bool SettingsPage::keyPressed (const juce::KeyPress& key)
{
    if (key.isKeyCode (juce::KeyPress::escapeKey))
    {
        if (onClose)
            onClose();
        return true;
    }
    return false;
}

void SettingsPage::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    drawFrame (g, p, getLocalBounds(), "SETTINGS");
    const auto a = areasOf (getLocalBounds());
    drawFrame (g, p, a.random, "RANDOM");
    drawFrame (g, p, a.takes, "TAKES");
    drawFrame (g, p, a.kinds, "BLOCKS RANDOM CAN USE");

    g.setFont (labelFont());
    g.setColour (p.dim);
    auto rows = body (a.random);
    for (const auto* name : { "BLOCKS", "LFOS AND ENVELOPES", "MOVEMENT", "RANDOM PICKS" })
        g.drawText (name, rows.removeFromTop (rowHeight).removeFromLeft (labelWidth + 40), juce::Justification::centredLeft, false);

    auto takes = body (a.takes);
    g.drawText ("SAVED IN", takes.removeFromTop (rowHeight), juce::Justification::centredLeft, false);
    g.setColour (p.text);
    g.setFont (font (Face::Text, 15.0f));
    g.drawFittedText (takesPath, takes.removeFromTop (rowHeight), juce::Justification::centredLeft, 1, 0.8f);
}

void SettingsPage::resized()
{
    auto bar = getLocalBounds().removeFromTop (frameBarHeight - 1);
    close.setBounds (bar.removeFromRight (frameBarHeight).withSizeKeepingCentre (20, 20));

    const auto a = areasOf (getLocalBounds());
    auto rows = body (a.random);
    const auto row = [&rows] { return rows.removeFromTop (rowHeight).withTrimmedLeft (labelWidth + 40).withSizeKeepingCentre (rows.getWidth() - labelWidth - 40, buttonHeight); };
    blocks.setBounds (row().withWidth (200));
    modulators.setBounds (row().withWidth (200));
    movement.setBounds (row().withWidth (300));
    auto picks = row();
    defaults.setBounds (picks.removeFromRight (100));
    pickMorph.setBounds (picks.removeFromLeft (120));
    picks.removeFromLeft (8);
    pickTime.setBounds (picks.removeFromLeft (120));

    auto takes = body (a.takes);
    takes.removeFromTop (2 * rowHeight);
    auto buttons = takes.removeFromTop (buttonHeight);
    changeFolder.setBounds (buttons.removeFromLeft (100));
    buttons.removeFromLeft (8);
    openFolder.setBounds (buttons.removeFromLeft (100));

    auto grid = body (a.kinds);
    constexpr int across = 7;
    const auto cell = (grid.getWidth() - (across - 1) * 8) / across;
    for (size_t i = 0; i < kinds.size(); ++i)
    {
        const auto col = (int) i % across, line = (int) i / across;
        kinds[i]->setBounds (grid.getX() + col * (cell + 8), grid.getY() + line * (buttonHeight + 8), cell, buttonHeight);
    }
}

} // namespace toil
