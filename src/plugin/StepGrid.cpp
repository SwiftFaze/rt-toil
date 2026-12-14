#include "StepGrid.h"

#include "Style.h"

namespace skitter
{

void setParameter (juce::AudioProcessorValueTreeState& state, const juce::String& id, float value)
{
    auto* parameter = state.getParameter (id);
    jassert (parameter != nullptr);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    parameter->endChangeGesture();
}

StepGrid::StepGrid (SkitterProcessor& p) : processor (p), reader (p.state), shown (reader.read()) {}

//== Geometry

juce::Rectangle<int> StepGrid::paletteCell (int fx) const
{
    const auto left = getWidth() * fx / numFx, right = getWidth() * (fx + 1) / numFx;
    return { left, 0, right - left, paletteHeight };
}

juce::Rectangle<int> StepGrid::rowBounds (Row row) const
{
    const auto line = [&] (int top, int h) { return juce::Rectangle<int> (gutter, top, getWidth() - gutter, h); };
    switch (row)
    {
        case Row::fx:     return line (44, 52);
        case Row::x:      return line (102, 66);
        case Row::y:      return line (174, 66);
        case Row::chance: return line (246, 38);
        case Row::none:   break;
    }
    return {};
}

juce::Rectangle<int> StepGrid::cell (Row row, int step) const
{
    const auto r = rowBounds (row);
    const auto left = r.getWidth() * step / maxSteps, right = r.getWidth() * (step + 1) / maxSteps;
    const auto gap = step % 4 == 3 ? 5 : 2; // a wider gap after every fourth step
    return { r.getX() + left, r.getY(), right - left - gap, r.getHeight() };
}

StepGrid::Row StepGrid::rowAt (juce::Point<int> p) const
{
    for (const auto row : { Row::fx, Row::x, Row::y, Row::chance })
        if (rowBounds (row).contains (p))
            return row;
    return Row::none;
}

int StepGrid::stepAt (int x) const
{
    return juce::jlimit (0, maxSteps - 1, (x - gutter) * maxSteps / juce::jmax (1, getWidth() - gutter));
}

//== State

void StepGrid::refresh()
{
    const auto now = reader.read();
    const auto step = processor.getEngine().displayStep();

    const auto same = [] (const StepSpec& a, const StepSpec& b)
    {
        return a.fx == b.fx && juce::exactlyEqual (a.x, b.x) && juce::exactlyEqual (a.y, b.y)
            && juce::exactlyEqual (a.chance, b.chance);
    };
    if (step == playingStep && now.length == shown.length
        && std::equal (now.steps.begin(), now.steps.end(), shown.steps.begin(), same))
        return;

    shown = now;
    playingStep = step;
    repaint();
}

Fx StepGrid::soundingFx (int step) const
{
    // A Hold at the start of the loop carries on from the end of it.
    for (int back = 0; back < shown.length; ++back)
    {
        const auto fx = shown.steps[(size_t) ((step - back + shown.length) % shown.length)].fx;
        if (fx != Fx::Hold)
            return fx;
    }
    return Fx::None;
}

Fx StepGrid::labelledFx() const
{
    if (hoverPalette >= 0)
        return (Fx) hoverPalette;
    if (hoverStep >= 0 && shown.steps[(size_t) hoverStep].fx != Fx::None)
        return shown.steps[(size_t) hoverStep].fx;
    return brush;
}

juce::String StepGrid::describeStep (int step) const
{
    const auto& s = shown.steps[(size_t) step];
    const auto title = "Step " + juce::String (step + 1) + ":  ";
    const auto chance = ",  fires " + juce::String (juce::roundToInt (s.chance * 100.0f)) + " % of the time";

    if (s.fx == Fx::None)
        return title + "empty. Click the top row to add "
             + (brush == Fx::None ? "an effect from the palette." : juce::String (info (brush).name) + ".");
    if (s.fx == Fx::Hold)
        return title + "Hold,  keeps the previous effect running" + chance;
    return title + info (s.fx).name + ",  " + juce::String (info (s.fx).xName).toLowerCase() + " "
         + describeX (s.fx, s.x) + ",  " + juce::String (info (s.fx).yName).toLowerCase() + " "
         + describeY (s.fx, s.y) + chance;
}

void StepGrid::updateHint()
{
    if (onHint == nullptr)
        return;
    if (hoverPalette < 0)
    {
        onHint (hoverStep >= 0 ? describeStep (hoverStep) : juce::String());
        return;
    }

    const auto fx = (Fx) hoverPalette;
    if (fx == Fx::None)
        onHint ("Erase:  click to select, then paint over steps. Right-clicking a step also clears it.");
    else if (fx == Fx::Hold)
        onHint ("Hold:  keeps the previous step's effect running instead of restarting it.");
    else
        onHint (juce::String (info (fx).name) + ":  click to select, then paint it on the steps. MIDI note "
                + juce::MidiMessage::getMidiNoteName (firstFxNote + hoverPalette - firstAudibleFx, true, true, 3)
                + " plays it live.");
}

//== Editing

void StepGrid::edit (Row row, int step, float value)
{
    using Field = ids::StepField;
    const auto field = row == Row::fx ? Field::fx : row == Row::x ? Field::x : row == Row::y ? Field::y : Field::chance;
    auto* parameter = processor.state.getParameter (ids::step (step, field));
    if (gestures.insert (parameter).second)
        parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void StepGrid::dragTo (juce::Point<int> p)
{
    const auto step = stepAt (p.x);
    if (dragRow == Row::fx)
    {
        edit (Row::fx, step, paintValue);
    }
    else if (dragRow != Row::none)
    {
        const auto r = rowBounds (dragRow).toFloat();
        edit (dragRow, step, juce::jlimit (0.0f, 1.0f, (r.getBottom() - (float) p.y) / r.getHeight()));
    }
    hoverStep = step;
    refresh();
    updateHint();
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    if (hoverPalette >= 0)
    {
        brush = (Fx) hoverPalette;
        repaint();
        return;
    }

    dragRow = rowAt (e.getPosition());
    if (dragRow == Row::none)
        return;
    if (dragRow == Row::fx)
    {
        // Clicking a step that already has the brush's effect clears it.
        const auto erase = e.mods.isPopupMenu() || shown.steps[(size_t) stepAt (e.x)].fx == brush;
        paintValue = (float) (erase ? Fx::None : brush);
    }
    dragTo (e.getPosition());
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (dragRow != Row::none)
        dragTo (e.getPosition());
}

void StepGrid::mouseUp (const juce::MouseEvent&)
{
    for (auto* parameter : gestures)
        parameter->endChangeGesture();
    gestures.clear();
    dragRow = Row::none;
}

void StepGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto row = rowAt (e.getPosition());
    if (row == Row::none || row == Row::fx)
        return;
    edit (row, stepAt (e.x), row == Row::chance ? 1.0f : 0.5f);
    refresh();
    updateHint();
}

void StepGrid::mouseMove (const juce::MouseEvent& e)
{
    const auto palette = e.y < paletteHeight ? juce::jlimit (0, numFx - 1, e.x * numFx / juce::jmax (1, getWidth())) : -1;
    const auto step = rowAt (e.getPosition()) != Row::none ? stepAt (e.x) : -1;
    if (palette != hoverPalette || step != hoverStep)
    {
        hoverPalette = palette;
        hoverStep = step;
        repaint();
    }
    updateHint();
}

void StepGrid::mouseExit (const juce::MouseEvent&)
{
    hoverPalette = hoverStep = -1;
    repaint();
    updateHint();
}

//== Painting

void StepGrid::paintPalette (juce::Graphics& g) const
{
    for (int i = 0; i < numFx; ++i)
    {
        const auto fx = (Fx) i;
        const auto area = paletteCell (i).withTrimmedRight (2);
        const auto colour = style::fxColour (fx);
        const auto selected = fx == brush;

        g.setColour (i == hoverPalette ? colour.brighter (0.15f) : colour);
        g.fillRect (area);
        g.setColour (style::textOn (colour));
        g.setFont (style::font (14.0f, selected));
        g.drawText (fx == Fx::None ? "Erase" : info (fx).name, area, juce::Justification::centred);
        if (selected)
        {
            g.setColour (style::ink);
            g.drawRect (area, 3);
        }
    }
}

void StepGrid::paintStep (juce::Graphics& g, int step) const
{
    const auto& s = shown.steps[(size_t) step];
    const auto area = cell (Row::fx, step);
    const auto inLoop = step < shown.length;
    const auto alpha = inLoop ? 1.0f : 0.3f;

    if (s.fx == Fx::None || s.fx == Fx::Hold)
    {
        g.setColour (style::panelDark.withAlpha (alpha));
        g.fillRect (area);
    }

    if (s.fx == Fx::Hold)
    {
        // A band reaching back to the previous step shows what is being held.
        const auto held = inLoop ? soundingFx (step) : Fx::None;
        const auto reach = step == 0 ? 0 : step % 4 == 0 ? 5 : 2;
        g.setColour ((held == Fx::None ? style::line : style::fxColour (held)).withAlpha (alpha));
        g.fillRect (area.withSizeKeepingCentre (area.getWidth(), 14).withLeft (area.getX() - reach));
    }
    else if (s.fx != Fx::None)
    {
        const auto colour = style::fxColour (s.fx);
        g.setColour (colour.withAlpha (alpha));
        g.fillRect (area);
        g.setColour (style::textOn (colour).withAlpha (alpha));
        g.setFont (style::font (17.0f, true));
        g.drawText (info (s.fx).code, area, juce::Justification::centred);
    }

    if (inLoop && step == playingStep)
    {
        g.setColour (style::ink);
        g.fillRect (area.getX(), area.getY() - 7, area.getWidth(), 5);
    }
    if (step == hoverStep)
    {
        g.setColour (style::ink);
        g.drawRect (area, 1);
    }
}

void StepGrid::paintLane (juce::Graphics& g, Row row, int step, float value) const
{
    const auto& s = shown.steps[(size_t) step];
    const auto area = cell (row, step);
    const auto inLoop = step < shown.length;
    const auto hasXy = s.fx != Fx::None && s.fx != Fx::Hold;
    const auto live = inLoop && (row == Row::chance ? s.fx != Fx::None : hasXy);

    g.setColour (style::panelDark.withAlpha (inLoop ? 0.7f : 0.3f));
    g.fillRect (area);

    auto bar = area;
    bar = bar.removeFromBottom (juce::jmax (2, juce::roundToInt ((float) area.getHeight() * value)));
    if (! live)
    {
        g.setColour (style::line.withAlpha (inLoop ? 0.5f : 0.2f));
        g.fillRect (bar.removeFromTop (2));
        return;
    }
    g.setColour (row == Row::chance ? style::inkSoft : style::fxColour (s.fx));
    g.fillRect (bar);
    g.setColour (style::ink);
    g.fillRect (bar.removeFromTop (2));
}

void StepGrid::paint (juce::Graphics& g)
{
    paintPalette (g);

    const auto& labels = info (labelledFx());
    const auto label = [&] (Row row, const juce::String& title, const juce::String& subtitle)
    {
        auto area = rowBounds (row).withX (0).withWidth (gutter - 8);
        area = area.withSizeKeepingCentre (area.getWidth(), subtitle.isEmpty() ? 16 : 32);
        g.setColour (style::ink);
        g.setFont (style::font (14.0f, true));
        g.drawText (title, area.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (style::inkSoft);
        g.setFont (style::font (13.0f));
        g.drawText (subtitle, area, juce::Justification::centredLeft);
    };
    label (Row::fx, "Effect", {});
    label (Row::x, "X", labels.xName);
    label (Row::y, "Y", labels.yName);
    label (Row::chance, "Chance", {});

    for (int i = 0; i < maxSteps; ++i)
    {
        const auto& s = shown.steps[(size_t) i];
        paintStep (g, i);
        paintLane (g, Row::x, i, s.x);
        paintLane (g, Row::y, i, s.y);
        paintLane (g, Row::chance, i, s.chance);
    }
}

} // namespace skitter
