#include "Duct.h"

namespace toil
{

namespace
{
void drawTarget (juce::Graphics& g, juce::Rectangle<float> ring, bool over)
{
    if (over)
    {
        g.drawRect (ring, 2.0f);
        return;
    }
    juce::Path outline, dashes;
    outline.addRectangle (ring);
    const float pattern[] { 3.0f, 2.0f };
    juce::PathStrokeType (1.25f).createDashedStroke (dashes, outline, pattern, 2);
    g.fillPath (dashes);
}
}

juce::Rectangle<int> Duct::drawnArea() const
{
    juce::Rectangle<int> area;
    for (const auto& run : runs)
        area = area.getUnion (run.path.getBounds().expanded (8.0f).getSmallestIntegerContainer());
    area = area.getIntersection (rackView);
    for (const auto& plug : plugs)
        area = area.getUnion (plug.box.expanded (44.0f, 4.0f).getSmallestIntegerContainer());
    for (const auto& outlet : outlets)
        area = area.getUnion (outlet.box.expanded (2.0f).getSmallestIntegerContainer());
    for (const auto& socket : sockets)
        area = area.getUnion (socket.box.expanded (2.0f).getSmallestIntegerContainer());
    return area;
}

void Duct::set (juce::Rectangle<int> newRackView, std::vector<Run> newRuns, std::vector<Plug> newPlugs,
                std::vector<Outlet> newOutlets, std::vector<Socket> newSockets, std::vector<Jack> newJacks, bool newFade)
{
    const auto before = drawnArea();
    rackView = newRackView;
    runs = std::move (newRuns);
    plugs = std::move (newPlugs);
    outlets = std::move (newOutlets);
    sockets = std::move (newSockets);
    jacks = std::move (newJacks);
    fade = newFade;
    if (hoverPlug >= (int) plugs.size())
        hoverPlug = -1;
    if (hoverOutlet >= (int) outlets.size())
        hoverOutlet = -1;
    if (overJack >= (int) jacks.size())
        overJack = -1;
    if (dragging)
        repaint();
    else
        repaint (before.getUnion (drawnArea()));
}

void Duct::setGrow (float g)
{
    if (g == grow)
        return;
    grow = g;
    repaint (drawnArea());
}

int Duct::hoveredSource() const
{
    if (pressed >= 0)
        return pressed;
    if (holding)
        return held.source;
    if (hover >= 0)
        return hover;
    if (hoverOutlet >= 0)
        return outlets[(size_t) hoverOutlet].source;
    if (hoverPlug >= 0)
        return plugs[(size_t) hoverPlug].source;
    return -1;
}

void Duct::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto anyLit = fade || std::any_of (runs.begin(), runs.end(), [] (const Run& r) { return r.lit; });
    const auto litGroup = [&] (int group)
    {
        return std::any_of (runs.begin(), runs.end(), [group] (const Run& r) { return r.group == group && r.lit; });
    };
    {
        const juce::Graphics::ScopedSaveState clipped (g);
        g.reduceClipRegion (rackView);
        for (const auto pass : { false, true }) // the lit cables on top
            for (const auto& run : runs)
            {
                if (run.lit != pass)
                    continue;
                g.setColour (run.colour.withMultipliedAlpha (anyLit && ! run.lit ? 0.22f : 1.0f));
                {
                    // A break wherever another cable runs over this one.
                    const juce::Graphics::ScopedSaveState saved (g);
                    for (const auto gap : run.gaps)
                        g.excludeClipRegion (juce::Rectangle<float> (6.0f, 6.0f).withCentre (gap).getSmallestIntegerContainer());
                    const juce::PathStrokeType stroke (run.lit ? 2.25f : 1.5f);
                    if (grow < 1.0f)
                    {
                        // Drawn in from the outlet, every branch at once.
                        juce::Path part;
                        for (const auto& line : run.lines)
                        {
                            const auto path = cablePath (line);
                            const float pattern[] { juce::jmax (0.01f, path.getLength() * grow), path.getLength() + 1.0f };
                            stroke.createDashedStroke (part, path, pattern, 2);
                            g.fillPath (part);
                        }
                    }
                    else
                        g.strokePath (run.path, stroke);
                }
                for (const auto& [tip, right] : run.arrows)
                {
                    const auto back = right ? -7.0f : 7.0f;
                    juce::Path arrow;
                    arrow.addTriangle (tip.x + back, tip.y - 4.0f, tip.x, tip.y, tip.x + back, tip.y + 4.0f);
                    g.fillPath (arrow);
                }
            }

        // The plugs beside the knobs: the source's number on cyan, and the depth while one
        // is dragged.
        for (int i = 0; i < (int) plugs.size(); ++i)
        {
            const auto& plug = plugs[(size_t) i];
            const auto hot = i == hoverPlug || (holding && plug.slot == held.slot && plug.knob == held.knob);
            const auto alpha = (anyLit && ! hot && ! litGroup (plug.source) ? 0.22f : 1.0f) * (grow < 1.0f ? grow * grow : 1.0f);
            g.setColour ((hot ? p.text : p.cyan).withMultipliedAlpha (alpha));
            g.fillRect (plug.box);
            g.setColour (p.ground.withMultipliedAlpha (alpha));
            g.setFont (font (Face::Mono, 8.5f));
            g.drawText (plug.tag, plug.box.translated (0.0f, 0.5f), juce::Justification::centred, false);
            if (hot && holding)
            {
                g.setColour (p.text);
                g.setFont (labelFont());
                g.drawText (juce::String (juce::roundToInt (plug.amount * 100.0f)) + " %",
                            plug.box.withWidth (40.0f).translated (-44.0f, 0.0f).withSizeKeepingCentre (40.0f, 14.0f),
                            juce::Justification::centredRight);
            }
        }
    }

    // The outlets on the shelf's edge: a dot in one that has a cable.
    for (int i = 0; i < (int) outlets.size(); ++i)
    {
        const auto& outlet = outlets[(size_t) i];
        const auto hot = i == hoverOutlet;
        g.setColour (hot ? p.text : p.ground);
        g.fillRect (outlet.box);
        g.setColour (outlet.on ? p.cyan : p.faint);
        g.drawRect (outlet.box, 1.5f);
        if (outlet.patched && ! hot)
            g.fillRect (outlet.box.withSizeKeepingCentre (3.0f, 3.0f));
    }

    for (const auto& socket : sockets)
    {
        const auto hot = socket.source == hover || socket.source == pressed;
        const auto patched = ! socket.colour.isTransparent();
        const auto edge = patched ? socket.colour : p.text;
        g.setColour (hot ? p.text : p.ground);
        g.fillRect (socket.box);
        g.setColour (edge);
        g.drawRect (socket.box, 1.5f);
        if (patched && ! hot)
            g.fillRect (socket.box.withSizeKeepingCentre (3.0f, 3.0f));
    }

    // An IN in the hand: every OUT it could follow is outlined, solid under the mouse.
    if (dragging && pressed >= 0)
    {
        g.setColour (p.cyan);
        for (int k = 0; k < (int) jacks.size(); ++k)
            if (rackView.toFloat().contains (jacks[(size_t) k].box.getCentre()))
                drawTarget (g, jacks[(size_t) k].box.expanded (4.0f), k == overJack);
        if (overJack >= 0 && ! jacks[(size_t) overJack].pane.isEmpty()
            && ! jacks[(size_t) overJack].box.expanded (6.0f).contains (dragAt.toFloat()))
            g.drawRect (jacks[(size_t) overJack].pane.getIntersection (rackView), 2); // over the block itself
        if (overJack < 0)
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

const Duct::Outlet* Duct::outletAt (juce::Point<int> at) const
{
    for (const auto& outlet : outlets)
        if (outlet.box.expanded (4.0f).contains (at.toFloat()))
            return &outlet;
    return nullptr;
}

int Duct::plugAt (juce::Point<int> at) const
{
    if (! rackView.contains (at))
        return -1;
    for (int i = (int) plugs.size(); --i >= 0;)
        if (plugs[(size_t) i].box.expanded (3.0f).contains (at.toFloat()))
            return i;
    return -1;
}

int Duct::jackAt (juce::Point<int> at) const
{
    if (! rackView.contains (at))
        return -1;
    for (int k = 0; k < (int) jacks.size(); ++k)
        if (jacks[(size_t) k].box.expanded (6.0f).contains (at.toFloat()))
            return k;
    for (int k = 0; k < (int) jacks.size(); ++k)
        if (jacks[(size_t) k].pane.contains (at))
            return k;
    return -1;
}

bool Duct::hitTest (int x, int y)
{
    return dragging || holding || socketAt ({ x, y }) != nullptr || outletAt ({ x, y }) != nullptr || plugAt ({ x, y }) >= 0;
}

void Duct::mouseMove (const juce::MouseEvent& e)
{
    const auto* socket = socketAt (e.getPosition());
    const auto now = socket != nullptr ? socket->source : -1;
    const auto* outlet = socket != nullptr ? nullptr : outletAt (e.getPosition());
    const auto outletIndex = outlet != nullptr ? (int) (outlet - outlets.data()) : -1;
    const auto plug = socket != nullptr || outlet != nullptr ? -1 : plugAt (e.getPosition());
    if (now != hover || plug != hoverPlug || outletIndex != hoverOutlet)
    {
        hover = now;
        hoverPlug = plug;
        hoverOutlet = outletIndex;
        setMouseCursor (plug >= 0 ? juce::MouseCursor::UpDownResizeCursor
                        : now >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint (drawnArea());
        if (onChange)
            onChange();
    }
}

void Duct::mouseExit (const juce::MouseEvent&)
{
    if (dragging || holding)
        return;
    hover = hoverPlug = hoverOutlet = -1;
    repaint (drawnArea());
    if (onChange)
        onChange();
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
    const auto* outlet = outletAt (e.getPosition());
    pressedOutlet = outlet != nullptr && socketAt (e.getPosition()) == nullptr ? outlet->source : -1;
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
    if (pressedOutlet >= 0 && e.getDistanceFromDragStart() >= 4)
    {
        // Handed to the panel's drag and drop, so every knob that would take it shows.
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            const auto& p = paletteOf (*this);
            juce::Image image (juce::Image::ARGB, 13, 10, true);
            {
                juce::Graphics g (image);
                g.fillAll (p.cyan);
            }
            container->startDragging (sourceDragDescription (pressedOutlet), this, juce::ScaledImage (image), false);
        }
        pressedOutlet = -1;
        return;
    }
    if (pressed < 0 || e.getDistanceFromDragStart() < 4)
        return;
    dragging = true;
    dragAt = e.getPosition();
    overJack = jackAt (dragAt);
    const auto source = overJack >= 0 ? pressed : -1;
    const auto block = overJack >= 0 ? jacks[(size_t) overJack].block : -1;
    const auto changed = source != previewSource || block != previewBlock;
    previewSource = source;
    previewBlock = block;
    repaint();
    if (changed && onChange)
        onChange();
}

void Duct::mouseUp (const juce::MouseEvent&)
{
    if (holding)
    {
        holding = false;
        repaint (drawnArea());
        return;
    }
    pressedOutlet = -1;
    const auto source = pressed;
    const auto wasDragging = dragging;
    const auto over = overJack;
    pressed = -1;
    dragging = false;
    overJack = previewSource = previewBlock = -1;
    repaint();
    if (source >= 0 && ! wasDragging && onMenu)
        onMenu (source);
    else if (source >= 0 && over >= 0 && onFollow)
        onFollow (source, jacks[(size_t) over].block); // dropped anywhere else, nothing changes
    if (onChange)
        onChange();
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
        return socket->tip + ". Drag onto an OUT to follow it";
    if (const auto* outlet = outletAt (at))
        return outlet->name + ". Drag onto a knob to have it moved";
    if (const auto plug = plugAt (at); plug >= 0)
    {
        const auto& p = plugs[(size_t) plug];
        return p.name + ", " + juce::String (juce::roundToInt (p.amount * 100.0f)) + " %. Drag for depth, double-click removes";
    }
    return {};
}

} // namespace toil
