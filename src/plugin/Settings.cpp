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

// Two shelves: RANDOM (how it builds, and the blocks it can use), then TAKES, 8px apart
// and 8px in from the head and the deck. Raised, a strong line along the top, and the
// name across the top in mono, the way a block's title reads.
constexpr int nameHeight = 24;
constexpr int shelfGap = 8, kindRows = 3, kindsAcross = 7;
constexpr int randomRows = 4 + kindRows;

struct Areas
{
    juce::Rectangle<int> random, takes;
};

Areas areasOf (juce::Rectangle<int> page)
{
    auto inner = page.reduced (0, shelfGap);
    Areas a;
    a.random = inner.removeFromTop (nameHeight + pad + randomRows * rowHeight);
    inner.removeFromTop (shelfGap);
    a.takes = inner.removeFromTop (nameHeight + pad + rowHeight);
    return a;
}

// Under the shelf's name, in from its edges.
juce::Rectangle<int> body (juce::Rectangle<int> shelf)
{
    return shelf.withTrimmedTop (nameHeight).withTrimmedBottom (pad).reduced (pad + 4, 0);
}

void drawShelf (juce::Graphics& g, const Palette& p, juce::Rectangle<int> r, const juce::String& name)
{
    g.setColour (p.raised);
    g.fillRect (r);
    g.setColour (p.lineStrong);
    g.fillRect (r.removeFromTop (1));
    g.setColour (p.text);
    g.setFont (labelFont());
    g.drawText (name, r.withHeight (nameHeight).reduced (pad + 4, 0), juce::Justification::centredLeft, false);
}

constexpr int labelColumn = labelWidth + 40;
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
      blocks (1, maxModules, "Blocks"),
      modulators (0, maxSources, "LFOs and envelopes"),
      movement ({ "Less", "Normal", "More" }, "Movement"),
      pickMorph ("Morph", "Random picks the morph"),
      pickTime ("Morph time", "Random picks the morph time"),
      pickCables ("Cables", "Random wires cables: branches, returns, second inputs and what envelopes follow"),
      defaults ("Defaults", "Put Random back as it came"),
      changeFolder ("Change", "Choose a folder for takes"),
      openFolder ("Open", "Open in Explorer")
{
    setWantsKeyboardFocus (true);

    blocks.setTooltip ("How many blocks Random builds");
    modulators.setTooltip ("How many LFOs and envelopes Random brings");
    movement.setTooltip ("How many knobs Random moves");
    blocks.onChange = modulators.onChange = [this] { save(); };
    movement.onPick = [this] (int picked)
    {
        movement.setSelected (picked); // Segments leaves the choosing to its owner
        save();
    };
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
    pickCables.onClick = [this]
    {
        pickCables.setToggleState (! pickCables.getToggleState(), juce::dontSendNotification);
        save();
    };
    defaults.onClick = [this]
    {
        processor.setRollSettings ({});
        processor.library.setRollsMorph (false);
        processor.library.setRollsMorphTime (false);
        show();
    };
    for (auto* b : { &pickMorph, &pickTime, &pickCables, &defaults })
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
    pickCables.setToggleState (s.cables, juce::dontSendNotification);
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
    s.cables = pickCables.getToggleState();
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
    g.fillAll (p.ground); // over the page under it
    const auto a = areasOf (getLocalBounds());
    drawShelf (g, p, a.random, "RANDOM");
    drawShelf (g, p, a.takes, "TAKES");

    g.setFont (labelFont());
    g.setColour (p.dim);
    auto rows = body (a.random);
    for (const auto* name : { "BLOCKS", "LFOS AND ENVELOPES", "MOVEMENT", "RANDOM PICKS", "CAN USE" })
        g.drawText (name, rows.removeFromTop (rowHeight).removeFromLeft (labelColumn), juce::Justification::centredLeft, false);

    auto takes = body (a.takes);
    g.drawText ("SAVED IN", takes.removeFromLeft (labelColumn), juce::Justification::centredLeft, false);
    takes.removeFromRight (2 * 100 + 8 + 16); // Change and Open
    g.setColour (p.text);
    g.setFont (font (Face::Text, 15.0f));
    g.drawFittedText (takesPath, takes, juce::Justification::centredLeft, 1, 0.8f);
}

void SettingsPage::resized()
{
    const auto a = areasOf (getLocalBounds());
    auto rows = body (a.random);
    const auto row = [&rows] { return rows.removeFromTop (rowHeight).withTrimmedLeft (labelColumn).withSizeKeepingCentre (rows.getWidth() - labelColumn, buttonHeight); };
    blocks.setBounds (row().withWidth (200));
    modulators.setBounds (row().withWidth (200));
    movement.setBounds (row().withWidth (300));
    auto picks = row();
    defaults.setBounds (picks.removeFromRight (100));
    pickMorph.setBounds (picks.removeFromLeft (120));
    picks.removeFromLeft (8);
    pickTime.setBounds (picks.removeFromLeft (120));
    picks.removeFromLeft (8);
    pickCables.setBounds (picks.removeFromLeft (120));

    // The kinds, a 7 × 3 grid in the rows under CAN USE.
    const auto grid = rows.withTrimmedLeft (labelColumn);
    // Spread to the shelf's right edge exactly, so the last column lines up with Defaults.
    const auto edge = [&grid] (int col) { return grid.getX() + col * (grid.getWidth() + 8) / kindsAcross; };
    for (size_t i = 0; i < kinds.size(); ++i)
    {
        const auto col = (int) i % kindsAcross, line = (int) i / kindsAcross;
        kinds[i]->setBounds (edge (col), grid.getY() + line * rowHeight + (rowHeight - buttonHeight) / 2, edge (col + 1) - 8 - edge (col), buttonHeight);
    }

    auto buttons = body (a.takes).withSizeKeepingCentre (body (a.takes).getWidth(), buttonHeight);
    openFolder.setBounds (buttons.removeFromRight (100));
    buttons.removeFromRight (8);
    changeFolder.setBounds (buttons.removeFromRight (100));
}

} // namespace toil
