#include "Style.h"

#include "BinaryData.h"

namespace toil
{

Palette Palette::dark()
{
    using C = juce::Colour;
    return { C (0xff0c0c12), C (0xff14141c), C (0xff08080c), C (0xff2a2a36), C (0xff454556), C (0xfff0ece4),
             C (0xffa3a2b3), C (0xff85849a), C (0xffff3b2f), C (0xff2fd2c4), C (0xff0c0c12),
             { C (0xffff5a3c), C (0xffffc23d), C (0xff7ddc5a), C (0xff4aa8ff), C (0xffc48bff),
               C (0xffb0b0b8), C (0xffff4f9a), C (0xff3fd6c6), C (0xffc08a5a),
               C (0xffc8b4a0), C (0xffd7f25a), C (0xff8cc8ff), C (0xff7b86ff),
               C (0xfff0e6c8), C (0xff52e3a4), C (0xffffb070), C (0xff9ef0ff),
               C (0xffff9a8a), C (0xffe4e4ec), C (0xfff06bff), C (0xffffc8ec) } };
}

Palette Palette::light()
{
    using C = juce::Colour;
    return { C (0xffebe8e0), C (0xfff5f3ee), C (0xffdedad0), C (0xffcdc8bc), C (0xffa39d90), C (0xff0c0c12),
             C (0xff4c4b5a), C (0xff5e5c6a), C (0xffef3326), C (0xff0a6f67), C (0xffebe8e0),
             { C (0xffd9361c), C (0xffb07800), C (0xff2f8a1e), C (0xff1f62c4), C (0xff7d42c9),
               C (0xff6b6b73), C (0xffd1246f), C (0xff0f8f82), C (0xff8a5a2e),
               C (0xff7a6248), C (0xff6a7f00), C (0xff2b6fae), C (0xff3b45c4),
               C (0xff7a6a40), C (0xff11845a), C (0xffb0561a), C (0xff13788c),
               C (0xffc0473a), C (0xff3e3e48), C (0xffa12bb8), C (0xffb0407e) } };
}

juce::Font font (Face face, float height, float spacing)
{
    static const auto load = [] (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); };
    static const auto display = load (fonts::ArchivoExpandedExtraBold_ttf, fonts::ArchivoExpandedExtraBold_ttfSize);
    static const auto text = load (fonts::ArchivoMedium_ttf, fonts::ArchivoMedium_ttfSize);
    static const auto mono = load (fonts::MartianMonoMedium_ttf, fonts::MartianMonoMedium_ttfSize);
    const auto typeface = face == Face::Display ? display : face == Face::Text ? text : mono;
    return juce::Font (juce::FontOptions (typeface).withPointHeight (height).withKerningFactor (spacing));
}

void drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour)
{
    const auto s = juce::jmin (area.getWidth(), area.getHeight());
    const auto r = area.withSizeKeepingCentre (s, s);
    const auto at = [&] (float x, float y) { return juce::Point<float> { r.getX() + x * s, r.getY() + y * s }; };
    const auto box = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (at (x, y), at (x + w, y + h)); };
    const auto line = juce::jmax (1.0f, s * 0.1f);
    g.setColour (colour);
    juce::Path p;

    switch (icon)
    {
        case Icon::Dice:
            g.drawRect (r, line);
            for (const auto d : { 0.3f, 0.5f, 0.7f })
                g.fillRect (box (d - 0.07f, d - 0.07f, 0.14f, 0.14f));
            break;
        case Icon::Locked:
        case Icon::Unlocked:
            g.fillRect (box (0.12f, 0.45f, 0.76f, 0.5f));
            p.startNewSubPath (at (0.28f, 0.45f));
            p.lineTo (at (0.28f, 0.1f));
            p.lineTo (at (0.72f, 0.1f));
            p.lineTo (at (0.72f, icon == Icon::Locked ? 0.45f : 0.25f));
            g.strokePath (p, juce::PathStrokeType (line));
            break;
        case Icon::Back:
            p.addTriangle (at (0.8f, 0.1f), at (0.8f, 0.9f), at (0.15f, 0.5f));
            g.fillPath (p);
            break;
        case Icon::Forward:
        case Icon::Play:
            p.addTriangle (at (0.2f, 0.1f), at (0.2f, 0.9f), at (0.85f, 0.5f));
            g.fillPath (p);
            break;
        case Icon::Star:
        case Icon::StarFilled:
            p.addStar (at (0.5f, 0.53f), 5, s * 0.22f, s * 0.5f);
            if (icon == Icon::StarFilled)
                g.fillPath (p);
            g.strokePath (p, juce::PathStrokeType (line * 0.8f));
            break;
        case Icon::List:
            for (const auto y : { 0.2f, 0.5f, 0.8f })
                g.fillRect (box (0.1f, y - 0.05f, 0.8f, 0.1f));
            break;
        case Icon::Stop:
            g.fillRect (box (0.15f, 0.15f, 0.7f, 0.7f));
            break;
        case Icon::Folder:
            p.startNewSubPath (at (0.05f, 0.85f));
            p.lineTo (at (0.05f, 0.15f));
            p.lineTo (at (0.42f, 0.15f));
            p.lineTo (at (0.52f, 0.3f));
            p.lineTo (at (0.95f, 0.3f));
            p.lineTo (at (0.95f, 0.85f));
            p.closeSubPath();
            g.strokePath (p, juce::PathStrokeType (line));
            break;
        case Icon::Plus:
            g.fillRect (box (0.45f, 0.1f, 0.1f, 0.8f));
            g.fillRect (box (0.1f, 0.45f, 0.8f, 0.1f));
            break;
        case Icon::Cross:
        {
            juce::Path cross;
            cross.startNewSubPath (at (0.2f, 0.2f));
            cross.lineTo (at (0.8f, 0.8f));
            cross.startNewSubPath (at (0.8f, 0.2f));
            cross.lineTo (at (0.2f, 0.8f));
            g.strokePath (cross, juce::PathStrokeType (line));
            break;
        }
        case Icon::Minimise:
            // A bar at the foot: the block folds down to a strip.
            g.fillRect (box (0.15f, 0.7f, 0.7f, 0.12f));
            break;
        case Icon::Duplicate:
            // Two squares, one over the other: a copy.
            g.drawRect (box (0.1f, 0.1f, 0.55f, 0.55f), line);
            g.fillRect (box (0.35f, 0.35f, 0.55f, 0.55f));
            break;
        case Icon::Minus:
            g.fillRect (box (0.1f, 0.45f, 0.8f, 0.1f));
            break;
        case Icon::Gear:
        {
            // A ring with eight square teeth.
            const auto centre = at (0.5f, 0.5f);
            g.drawEllipse (juce::Rectangle<float> (s * 0.5f, s * 0.5f).withCentre (centre), line);
            for (int t = 0; t < 8; ++t)
            {
                const auto a = (float) t * juce::MathConstants<float>::twoPi / 8.0f;
                juce::Path tooth;
                tooth.addRectangle (-s * 0.07f, -s * 0.44f, s * 0.14f, s * 0.16f);
                tooth.applyTransform (juce::AffineTransform::rotation (a).translated (centre));
                g.fillPath (tooth);
            }
            break;
        }
        case Icon::Expand:
            // Arrows out to both sides: the block opens back up.
            p.addTriangle (at (0.05f, 0.5f), at (0.35f, 0.25f), at (0.35f, 0.75f));
            p.addTriangle (at (0.95f, 0.5f), at (0.65f, 0.25f), at (0.65f, 0.75f));
            g.fillPath (p);
            break;
        case Icon::Reset:
        {
            // An arrow most of the way round a circle, back to the start.
            const auto centre = at (0.5f, 0.5f);
            p.addCentredArc (centre.x, centre.y, s * 0.36f, s * 0.36f, 0.0f, 0.5f, 5.4f, true);
            g.strokePath (p, juce::PathStrokeType (line));
            juce::Path head;
            const auto tip = centre + juce::Point<float> (std::sin (0.5f), -std::cos (0.5f)) * (s * 0.36f);
            head.addTriangle (tip + juce::Point<float> (-0.2f, -0.18f) * s, tip + juce::Point<float> (0.2f, -0.02f) * s,
                              tip + juce::Point<float> (-0.08f, 0.2f) * s);
            g.fillPath (head);
            break;
        }
    }
}

void Look::setPalette (const Palette& p)
{
    current = p;
    setColour (juce::PopupMenu::backgroundColourId, p.raised);
    setColour (juce::PopupMenu::textColourId, p.text);
    setColour (juce::PopupMenu::headerTextColourId, p.dim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, p.text);
    setColour (juce::PopupMenu::highlightedTextColourId, p.ground);
    setColour (juce::ScrollBar::thumbColourId, p.lineStrong);
    setColour (juce::ScrollBar::trackColourId, p.line.withAlpha (0.0f));
}

void Look::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (current.raised);
    g.setColour (current.lineStrong);
    g.drawRect (0, 0, width, height);
}

juce::Rectangle<int> Look::getTooltipBounds (const juce::String& tip, juce::Point<int> mouse, juce::Rectangle<int> parent)
{
    const auto width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font (Face::Text, 14.0f), tip)) + 20;
    return juce::Rectangle<int> (mouse.x + 12, mouse.y + 16, width, 28).constrainedWithin (parent);
}

void Look::drawTooltip (juce::Graphics& g, const juce::String& tip, int width, int height)
{
    g.fillAll (current.text);
    g.setColour (current.ground);
    g.setFont (font (Face::Text, 14.0f));
    g.drawText (tip, 0, 0, width, height, juce::Justification::centred);
}

const Palette& paletteOf (const juce::Component& component)
{
    if (const auto* look = dynamic_cast<const Look*> (&component.getLookAndFeel()))
        return look->palette();
    static const auto fallback = Palette::dark();
    return fallback;
}

void drawRail (juce::Graphics& g, const Palette& p, juce::Rectangle<int> r, const juce::String& name, RailEdge edge)
{
    g.setColour (p.raised);
    g.fillRect (r);
    g.setColour (p.lineStrong);
    g.fillRect (r.getX(), edge == RailEdge::Top ? r.getY() : r.getBottom() - 1, r.getWidth(), 1);
    const juce::Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi)
                        .translated ((float) r.getX(), (float) r.getBottom()));
    g.setColour (p.dim);
    g.setFont (labelFont());
    g.drawText (name, 0, 0, r.getHeight(), railLabelWidth, juce::Justification::centred, false);
}

juce::Path cablePath (const std::vector<juce::Point<float>>& points, float cut)
{
    // Repeated points and straight-through corners would make zero-length cuts.
    std::vector<juce::Point<float>> q;
    for (const auto& pt : points)
    {
        if (! q.empty() && q.back().getDistanceFrom (pt) < 0.01f)
            continue;
        q.push_back (pt);
        while (q.size() >= 3)
        {
            const auto a = q[q.size() - 3], b = q[q.size() - 2], c = q[q.size() - 1];
            const auto cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
            if (std::abs (cross) > 0.01f)
                break;
            q.erase (q.end() - 2);
        }
    }
    juce::Path path;
    if (q.size() < 2)
        return path;
    const auto toward = [] (juce::Point<float> from, juce::Point<float> to, float d)
    {
        const auto length = from.getDistanceFrom (to);
        return length <= 0.0f ? from : from + (to - from) * (d / length);
    };
    std::vector<float> cuts (q.size(), 0.0f);
    for (size_t i = 1; i + 1 < q.size(); ++i)
        cuts[i] = juce::jmin (cut, q[i - 1].getDistanceFrom (q[i]) * 0.5f, q[i].getDistanceFrom (q[i + 1]) * 0.5f);
    path.startNewSubPath (q[0]);
    for (size_t i = 1; i < q.size(); ++i)
    {
        path.lineTo (toward (q[i - 1], q[i], cuts[i - 1]));
        path.lineTo (toward (q[i], q[i - 1], cuts[i]));
    }
    return path;
}

} // namespace toil
