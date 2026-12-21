#include "Controls.h"

namespace toil
{

OutlineButton::OutlineButton (const juce::String& text, const juce::String& tip) : Button (text)
{
    setButtonText (text);
    setTooltip (tip);
    setWantsKeyboardFocus (false); // keeps R and the arrows working after a click
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void OutlineButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& p = paletteOf (*this);
    const auto on = getToggleState();
    const auto filled = on != (over && ! down);
    const auto accent = live && on ? p.red : p.text;
    if (filled)
        g.fillAll (accent);
    g.setColour (filled ? accent : p.lineStrong);
    g.drawRect (getLocalBounds());
    g.setColour ((filled ? (live && on ? obiInk : p.ground) : p.text).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    g.setFont (labelFont());
    g.drawText (getButtonText().toUpperCase(), getLocalBounds(), juce::Justification::centred);
}

IconButton::IconButton (Icon i, const juce::String& name) : Button (name), icon (i)
{
    setTitle (name);
    setTooltip (name);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void IconButton::setIcon (Icon newIcon)
{
    if (icon == newIcon)
        return;
    icon = newIcon;
    repaint();
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& p = paletteOf (*this);
    const auto filled = isEnabled() && getToggleState() != (over && ! down);
    if (filled)
        g.fillAll (p.text);
    g.setColour (filled ? p.text : p.lineStrong);
    g.drawRect (getLocalBounds());
    const auto size = (float) juce::jmin (getWidth(), getHeight()) * 0.46f;
    drawIcon (g, icon, getLocalBounds().toFloat().withSizeKeepingCentre (size, size),
              (filled ? p.ground : p.text).withMultipliedAlpha (isEnabled() ? 1.0f : 0.3f));
}

//==============================================================================

Segments::Segments (juce::StringArray n, const juce::String& title) : names (std::move (n))
{
    setTitle (title);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Segments::setSelected (int index)
{
    if (selected == index)
        return;
    selected = index;
    repaint();
}

int Segments::indexAt (juce::Point<int> p) const
{
    return juce::jlimit (0, names.size() - 1, p.x * names.size() / juce::jmax (1, getWidth()));
}

void Segments::mouseDown (const juce::MouseEvent& e)
{
    if (onPick)
        onPick (indexAt (e.getPosition()));
}

void Segments::mouseMove (const juce::MouseEvent& e)
{
    hovered = indexAt (e.getPosition());
    repaint();
}

void Segments::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void Segments::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    g.setFont (labelFont());
    for (int i = 0; i < names.size(); ++i)
    {
        const auto left = i * getWidth() / names.size(), right = (i + 1) * getWidth() / names.size();
        const juce::Rectangle<int> cell (left, 0, right - left, getHeight());
        if (i == selected || i == hovered)
        {
            g.setColour (i == selected ? p.text : p.raised);
            g.fillRect (cell);
        }
        g.setColour (i == selected ? p.ground : p.text);
        g.drawText (names[i].toUpperCase(), cell, juce::Justification::centred);
        g.setColour (p.lineStrong);
        if (i > 0)
            g.fillRect (left, 0, 1, getHeight());
    }
    g.setColour (p.lineStrong);
    g.drawRect (getLocalBounds());
}

//==============================================================================

Dial::Dial (const juce::String& text) : label (text)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setTitle (text);
    setWantsKeyboardFocus (false);
    setMouseDragSensitivity (180);
}

void Dial::setMotion (KnobSpan newSpan, float now, bool isMoving)
{
    if (moving == isMoving && std::abs (now - liveValue) < 0.002f
        && std::abs (newSpan.low - span.low) < 0.002f && std::abs (newSpan.high - span.high) < 0.002f)
        return;
    span = newSpan;
    liveValue = now;
    moving = isMoving;
    repaint();
}

PowerSquare::PowerSquare() : Button ("Power")
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
}

void PowerSquare::show (bool nowOn, juce::Colour newColour)
{
    if (on == nowOn && colour == newColour)
        return;
    on = nowOn;
    colour = newColour;
    repaint();
}

void PowerSquare::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& p = paletteOf (*this);
    const auto marker = getLocalBounds().withSizeKeepingCentre (10, 10);
    const auto c = colour.isTransparent() ? p.text : colour;
    g.setColour (on ? c : over ? c : p.faint);
    if (on)
        g.fillRect (marker);
    else
        g.drawRect (marker);
    if (over)
    {
        g.setColour (p.text);
        g.drawRect (marker.expanded (3));
    }
}

juce::String sourceDragDescription (int source) { return "source:" + juce::String (source); }

int sourceFromDragDescription (const juce::var& description)
{
    const auto text = description.toString();
    return text.startsWith ("source:") ? text.fromFirstOccurrenceOf (":", false, false).getIntValue() : -1;
}

void Dial::setLit (bool on)
{
    if (lit == on)
        return;
    lit = on;
    repaint();
}

bool Dial::dropWanted() const
{
    if (chip == nullptr || ! isEnabled())
        return false;
    const auto* container = juce::DragAndDropContainer::findParentDragContainerFor (const_cast<Dial*> (this));
    if (container == nullptr || ! container->isDragAndDropActive())
        return false;
    const auto source = sourceFromDragDescription (container->getCurrentDragDescription());
    return source >= 0 && source != ownSource;
}

bool Dial::isInterestedInDragSource (const SourceDetails& details)
{
    const auto source = sourceFromDragDescription (details.description);
    return chip != nullptr && isEnabled() && source >= 0 && source != ownSource;
}

void Dial::itemDragEnter (const SourceDetails&)
{
    dropOver = true;
    repaint();
}

void Dial::itemDragExit (const SourceDetails&)
{
    dropOver = false;
    repaint();
}

void Dial::itemDropped (const SourceDetails& details)
{
    dropOver = false;
    if (onTouch)
        onTouch();
    chip->assign (moverOf (sourceFromDragDescription (details.description)));
    repaint();
}

void Dial::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (chip != nullptr)
        {
            if (onTouch)
                onTouch();
            chip->showMenu();
        }
        return;
    }
    if (onTouch)
        onTouch();
    Slider::mouseDown (e);
}

void Dial::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (onTouch)
        onTouch();
    Slider::mouseDoubleClick (e);
}

void Dial::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (onTouch)
        onTouch();
    Slider::mouseWheelMove (e, wheel);
}

void Dial::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    auto area = getLocalBounds().toFloat();
    const auto text = area.removeFromBottom (16.0f);
    const auto centre = area.getCentre();
    const auto radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 6.0f;
    const auto angle = [] (float v) { return juce::jmap (v, -2.4f, 2.4f); };
    const auto arc = [&] (float from, float to, float r, float thickness, juce::Colour colour)
    {
        juce::Path path;
        path.addCentredArc (centre.x, centre.y, r, r, 0.0f, angle (juce::jmin (from, to)), angle (juce::jmax (from, to)), true);
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (thickness));
    };
    const auto hand = [&] (float v, float from, float to, float thickness, juce::Colour colour)
    {
        const auto a = angle (v);
        const juce::Point<float> direction { std::sin (a), -std::cos (a) };
        g.setColour (colour);
        g.drawLine ({ centre + direction * from, centre + direction * to }, thickness);
    };

    const auto value = (float) valueToProportionOfLength (getValue());
    arc (0.0f, 1.0f, radius, 2.0f, p.lineStrong);
    arc (bipolar ? 0.5f : 0.0f, value, radius, 3.0f, p.text);
    hand (value, radius * 0.45f, radius, 3.0f, p.text);
    if (moving)
    {
        arc (span.low, span.high, radius + 4.0f, 1.5f, p.dim);
        hand (liveValue, radius - 2.0f, radius + 6.0f, 3.0f, p.red);
    }

    // A ring says this knob is moved by the tile under the mouse, or would take the source
    // in the hand: dashed, and solid while it's over this one.
    if (dropOver || lit || dropWanted())
    {
        g.setColour (dropOver ? p.cyan : lit ? p.cyan.withAlpha (0.8f) : p.cyan);
        const auto ring = juce::jmin (radius + 7.0f, juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 1.5f);
        const auto circle = juce::Rectangle<float> (ring * 2.0f, ring * 2.0f).withCentre (centre);
        if (dropOver || lit)
            g.drawEllipse (circle, dropOver ? 2.5f : 1.5f);
        else
        {
            juce::Path outline, dashes;
            outline.addEllipse (circle);
            const float pattern[] { 3.0f, 2.5f };
            juce::PathStrokeType (1.25f).createDashedStroke (dashes, outline, pattern, 2);
            g.fillPath (dashes);
        }
    }

    const auto active = isMouseOverOrDragging() && isEnabled() && valueText;
    g.setFont (active ? font (Face::Mono, 11.0f) : labelFont());
    g.setColour (active ? p.text : p.dim);
    // A few pixels clear of the next dial's label, squeezing a long name to fit.
    g.drawFittedText (active ? valueText() : label.toUpperCase(), text.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
}

//==============================================================================

MoverChip::MoverChip()
{
    setTooltip ("Drag for depth, click for menu");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void MoverChip::set (Mover newMover, float newAmount)
{
    if (mover == newMover && std::abs (amount - newAmount) < 0.001f)
        return;
    mover = newMover;
    amount = newAmount;
    repaint();
}

void MoverChip::setNames (const juce::StringArray& newNames)
{
    if (names == newNames)
        return;
    names = newNames;
    repaint();
}

void MoverChip::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto area = getLocalBounds();
    if (mover == Mover::None)
        return;
    g.setFont (font (Face::Mono, 11.0f));
    g.setColour (isMouseOver() ? p.text : p.dim);
    g.drawText (dragged ? juce::String (juce::roundToInt (amount * 100.0f)) + " %" : names[(int) mover],
                area.withTrimmedBottom (3), juce::Justification::centred);

    const auto bar = area.withSizeKeepingCentre (44, area.getHeight()).removeFromBottom (2);
    g.setColour (p.line);
    g.fillRect (bar);
    g.setColour (p.dim);
    g.fillRect (bar.withWidth (juce::roundToInt ((float) bar.getWidth() * amount)));
}

void MoverChip::mouseDown (const juce::MouseEvent&)
{
    amountAtStart = amount;
    dragged = false;
}

void MoverChip::mouseDrag (const juce::MouseEvent& e)
{
    if (mover == Mover::None || (! dragged && std::abs (e.getDistanceFromDragStartY()) < 3))
        return;
    dragged = true;
    set (mover, juce::jlimit (0.0f, 1.0f, amountAtStart - (float) e.getDistanceFromDragStartY() / 120.0f));
    if (onChange)
        onChange (mover, amount);
}

namespace
{
constexpr int newLfo = 1000, newEnvelope = 1001; // menu ids past any source
}

void MoverChip::mouseUp (const juce::MouseEvent&)
{
    if (dragged)
    {
        dragged = false;
        repaint();
        return;
    }
    showMenu();
}

void MoverChip::assign (Mover next)
{
    set (next, next == Mover::None ? 0.0f : amount > 0.0f ? amount : 0.4f);
    if (onChange)
        onChange (mover, amount);
}

void MoverChip::showMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addSectionHeader ("MODULATION");
    for (int i = 1; i < names.size(); ++i)
        menu.addItem (i + 1, names[i], true, i == (int) mover);
    if (mover != Mover::None)
        menu.addItem (1, "Remove " + names[(int) mover]);
    if (onCreate)
    {
        const auto room = names.size() - 1 < maxSources;
        menu.addSeparator();
        menu.addItem (newLfo, "New LFO", room);
        menu.addItem (newEnvelope, "New envelope", room);
    }
    // At the mouse: on block knobs the chip isn't shown, the cable is.
    const auto options = isShowing() ? juce::PopupMenu::Options().withTargetComponent (this) : juce::PopupMenu::Options().withMousePosition();
    menu.showMenuAsync (options, [safe = juce::Component::SafePointer<MoverChip> (this)] (int picked)
    {
        if (safe == nullptr || picked == 0)
            return;
        if (picked == newLfo || picked == newEnvelope)
        {
            const auto made = safe->onCreate (picked == newLfo ? SourceKind::Lfo : SourceKind::Envelope);
            if (safe == nullptr || made == Mover::None)
                return;
            safe->set (made, safe->amount > 0.0f ? safe->amount : 0.4f);
            if (safe->onChange)
                safe->onChange (safe->mover, safe->amount);
            return;
        }
        const auto next = (Mover) (picked - 1);
        safe->set (next, next == Mover::None ? 0.0f : safe->amount > 0.0f ? safe->amount : 0.4f);
        if (safe->onChange)
            safe->onChange (safe->mover, safe->amount);
    });
}

} // namespace toil
