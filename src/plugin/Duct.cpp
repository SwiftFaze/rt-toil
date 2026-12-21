#include "Duct.h"

namespace toil
{

juce::Rectangle<int> Duct::drawnArea() const
{
    auto area = tray;
    for (const auto& run : runs)
        area = area.getUnion (run.path.getBounds().getUnion (run.inRack.getBounds()).expanded (3.0f).getSmallestIntegerContainer());
    for (const auto& plug : plugs)
        area = area.getUnion (plug.box.expanded (40.0f, 4.0f).getSmallestIntegerContainer());
    for (const auto& socket : sockets)
        area = area.getUnion (socket.box.expanded (2.0f).getSmallestIntegerContainer());
    return area;
}

void Duct::set (juce::Rectangle<int> newRackView, juce::Rectangle<int> newTray, std::vector<Run> newRuns,
                std::vector<Plug> newPlugs, std::vector<Socket> newSockets)
{
    const auto before = drawnArea();
    rackView = newRackView;
    tray = newTray;
    runs = std::move (newRuns);
    plugs = std::move (newPlugs);
    sockets = std::move (newSockets);
    if (hoverPlug >= (int) plugs.size())
        hoverPlug = -1;
    repaint (before.getUnion (drawnArea()));
}

void Duct::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);

    // The tray between the MODULATION strip and the frames below: rungs across, like
    // perforated trunking. The frames' rules are its walls.
    g.setColour (p.lineStrong.withMultipliedAlpha (0.5f));
    for (auto x = tray.getX() + 24; x < tray.getRight(); x += 16)
    {
        g.fillRect (x, tray.getY() + 1, 1, 2);
        g.fillRect (x, tray.getBottom() - 3, 1, 2);
    }

    const auto anyLit = std::any_of (runs.begin(), runs.end(), [] (const Run& r) { return r.lit; });
    for (const auto pass : { false, true }) // the lit cables on top
        for (const auto& run : runs)
        {
            if (run.lit != pass)
                continue;
            g.setColour (run.colour.withMultipliedAlpha (run.lit || ! anyLit ? 1.0f : 0.35f));
            {
                // A break wherever another cable runs over this one.
                const juce::Graphics::ScopedSaveState saved (g);
                for (const auto gap : run.gaps)
                    g.excludeClipRegion (juce::Rectangle<float> (6.0f, 6.0f).withCentre (gap).getSmallestIntegerContainer());
                g.strokePath (run.path, juce::PathStrokeType (run.lit ? 2.0f : 1.5f));
                g.reduceClipRegion (rackView);
                g.strokePath (run.inRack, juce::PathStrokeType (run.lit ? 2.0f : 1.5f));
            }
            for (const auto end : run.ends)
                g.fillRect (juce::Rectangle<float> (6.0f, 3.0f).withCentre (end));
        }

    // The plugs beside the knobs, and the depth while one is dragged.
    for (int i = 0; i < (int) plugs.size(); ++i)
    {
        const auto& plug = plugs[(size_t) i];
        const auto hot = i == hoverPlug || (holding && plug.slot == held.slot && plug.knob == held.knob);
        g.setColour (hot ? p.text : p.cyan);
        g.fillRect (plug.box);
        if (hot && holding)
        {
            g.setFont (labelFont());
            g.drawText (juce::String (juce::roundToInt (plug.amount * 100.0f)) + " %",
                        plug.box.withWidth (40.0f).translated (-44.0f, 0.0f).withSizeKeepingCentre (40.0f, 14.0f),
                        juce::Justification::centredRight);
        }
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

int Duct::plugAt (juce::Point<int> at) const
{
    for (int i = (int) plugs.size(); --i >= 0;)
        if (plugs[(size_t) i].box.expanded (3.0f).contains (at.toFloat()))
            return i;
    return -1;
}

bool Duct::hitTest (int x, int y)
{
    return dragging || holding || socketAt ({ x, y }) != nullptr || plugAt ({ x, y }) >= 0;
}

void Duct::mouseMove (const juce::MouseEvent& e)
{
    const auto* socket = socketAt (e.getPosition());
    const auto now = socket != nullptr ? socket->source : -1;
    const auto plug = socket != nullptr ? -1 : plugAt (e.getPosition());
    if (now != hover || plug != hoverPlug)
    {
        hover = now;
        hoverPlug = plug;
        setMouseCursor (plug >= 0 ? juce::MouseCursor::UpDownResizeCursor
                        : now >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint (drawnArea());
    }
}

void Duct::mouseExit (const juce::MouseEvent&)
{
    hover = hoverPlug = -1;
    repaint (drawnArea());
}

void Duct::mouseDown (const juce::MouseEvent& e)
{
    dragging = holding = false;
    if (const auto plug = plugAt (e.getPosition()); plug >= 0)
    {
        pressed = -1;
        held = plugs[(size_t) plug];
        holding = true;
        repaint (drawnArea());
        return;
    }
    const auto* socket = socketAt (e.getPosition());
    pressed = socket != nullptr ? socket->source : -1;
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
    if (holding)
    {
        // Up for more, 150 px for the whole range; Shift for fine.
        const auto scale = e.mods.isShiftDown() ? 600.0f : 150.0f;
        const auto amount = juce::jlimit (0.0f, 1.0f, held.amount - (float) e.getDistanceFromDragStartY() / scale);
        if (onDepth)
            onDepth (held.slot, held.knob, held.mover, amount);
        return;
    }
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
    if (holding)
    {
        holding = false;
        repaint (drawnArea());
        return;
    }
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
    if (const auto plug = plugAt (e.getPosition()); plug >= 0)
    {
        holding = false;
        const auto removed = plugs[(size_t) plug];
        if (onDepth)
            onDepth (removed.slot, removed.knob, Mover::None, 0.0f);
        return;
    }
    if (const auto* socket = socketAt (e.getPosition()); socket != nullptr && onFollow)
        onFollow (socket->source, -1);
}

juce::String Duct::getTooltip()
{
    const auto at = getMouseXYRelative();
    if (const auto* socket = socketAt (at))
        return socket->tip;
    if (const auto plug = plugAt (at); plug >= 0)
    {
        const auto& p = plugs[(size_t) plug];
        return p.name + ", " + juce::String (juce::roundToInt (p.amount * 100.0f)) + " %. Drag for depth, double-click removes";
    }
    return {};
}

} // namespace toil
