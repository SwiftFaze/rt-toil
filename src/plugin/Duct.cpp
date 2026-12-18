#include "Duct.h"

namespace toil
{

juce::Rectangle<int> Duct::drawnArea() const
{
    auto area = tray;
    for (const auto& run : runs)
        area = area.getUnion (run.path.getBounds().expanded (3.0f).getSmallestIntegerContainer());
    for (const auto& socket : sockets)
        area = area.getUnion (socket.box.expanded (2.0f).getSmallestIntegerContainer());
    return area;
}

void Duct::set (juce::Rectangle<int> newTray, std::vector<Run> newRuns, std::vector<Socket> newSockets)
{
    const auto before = drawnArea();
    tray = newTray;
    runs = std::move (newRuns);
    sockets = std::move (newSockets);
    repaint (before.getUnion (drawnArea()));
}

void Duct::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);

    // The tray: a wall along the top, rungs down from it and up from the MODULATION
    // frame's rule, which is its floor. Like perforated trunking.
    g.setColour (p.lineStrong);
    g.fillRect (tray.getX(), tray.getY(), tray.getWidth(), 1);
    g.setColour (p.lineStrong.withMultipliedAlpha (0.5f));
    for (auto x = tray.getX() + 8; x < tray.getRight(); x += 16)
    {
        g.fillRect (x, tray.getY() + 1, 1, 3);
        g.fillRect (x, tray.getBottom() - 3, 1, 3);
    }

    const auto anyLit = std::any_of (runs.begin(), runs.end(), [] (const Run& r) { return r.lit; });
    for (const auto pass : { false, true }) // the lit cables on top
        for (const auto& run : runs)
        {
            if (run.lit != pass)
                continue;
            const auto colour = run.colour.withMultipliedAlpha (run.lit || ! anyLit ? 1.0f : 0.35f);
            g.setColour (colour);
            g.strokePath (run.path, juce::PathStrokeType (run.lit ? 2.0f : 1.5f));
            for (const auto end : run.ends)
                g.fillRect (juce::Rectangle<float> (6.0f, 3.0f).withCentre (end));
        }

    for (const auto& socket : sockets)
    {
        const auto hot = socket.source == hover || socket.source == pressed;
        const auto patched = ! socket.colour.isTransparent();
        g.setColour (hot ? p.text : p.ground);
        g.fillRect (socket.box);
        if (patched && ! hot)
        {
            g.setColour (socket.colour);
            g.fillRect (socket.box.reduced (2.5f));
        }
        g.setColour (patched ? socket.colour : p.text);
        g.drawRect (socket.box, 1.5f);
    }

    if (dragging && pressed >= 0)
    {
        g.setColour (p.cyan);
        if (! target.isEmpty())
            g.drawRect (target, 2);
        for (const auto& socket : sockets)
            if (socket.source == pressed)
                g.drawLine ({ socket.box.getCentre(), dragAt.toFloat() }, 1.5f);
    }
}

const Duct::Socket* Duct::socketAt (juce::Point<int> at) const
{
    for (const auto& socket : sockets)
        if (socket.box.expanded (4.0f).contains (at.toFloat()))
            return &socket;
    return nullptr;
}

bool Duct::hitTest (int x, int y)
{
    return dragging || socketAt ({ x, y }) != nullptr;
}

void Duct::mouseMove (const juce::MouseEvent& e)
{
    const auto* socket = socketAt (e.getPosition());
    const auto now = socket != nullptr ? socket->source : -1;
    if (now != hover)
    {
        hover = now;
        setMouseCursor (now >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint (drawnArea());
    }
}

void Duct::mouseExit (const juce::MouseEvent&)
{
    hover = -1;
    repaint (drawnArea());
}

void Duct::mouseDown (const juce::MouseEvent& e)
{
    const auto* socket = socketAt (e.getPosition());
    pressed = socket != nullptr ? socket->source : -1;
    dragging = false;
    if (pressed >= 0 && e.mods.isPopupMenu())
    {
        const auto source = pressed;
        pressed = -1;
        if (onMenu)
            onMenu (source);
    }
}

void Duct::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed < 0 || e.getDistanceFromDragStart() < 4)
        return;
    dragging = true;
    dragAt = e.getPosition();
    target = {};
    if (blockAt)
        blockAt (dragAt, target);
    repaint();
}

void Duct::mouseUp (const juce::MouseEvent& e)
{
    const auto source = pressed;
    const auto wasDragging = dragging;
    pressed = -1;
    dragging = false;
    target = {};
    repaint();
    if (source < 0)
        return;
    if (! wasDragging)
    {
        if (onMenu)
            onMenu (source);
        return;
    }
    juce::Rectangle<int> outline;
    const auto block = blockAt ? blockAt (e.getPosition(), outline) : -1;
    if (onFollow)
        onFollow (source, block); // dropped off any block: pulled out, back to the input
}

void Duct::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const auto* socket = socketAt (e.getPosition()); socket != nullptr && onFollow)
        onFollow (socket->source, -1);
}

juce::String Duct::getTooltip()
{
    if (const auto* socket = socketAt (getMouseXYRelative()))
        return socket->tip;
    return {};
}

} // namespace toil
