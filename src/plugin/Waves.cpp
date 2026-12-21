#include "Waves.h"

namespace toil
{

void SourceStrip::setSweep (float at)
{
    if (at == sweep)
        return;
    sweep = at;
    repaint();
}

void SourceStrip::setDropping (bool isDropping)
{
    dropping = isDropping;
    repaint();
}

SourceStrip::SourceStrip (Processor& p) : processor (p)
{
    setTooltip ("Output, coloured by block");
}

void SourceStrip::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto area = getLocalBounds();
    const auto width = (float) area.getWidth();
    g.fillAll (p.sunk);

    constexpr int laneHeight = 2, laneGap = 1, overviewHeight = 12;
    const auto* sample = processor.usesSample() ? processor.sample() : nullptr;
    auto waveArea = area.reduced (0, 4);
    const auto lanes = waveArea.removeFromBottom (maxModules * (laneHeight + laneGap));
    if (sample != nullptr)
        waveArea.removeFromTop (overviewHeight);
    const auto centre = (float) waveArea.getCentreY(), reach = (float) waveArea.getHeight() * 0.48f;
    const auto& scope = processor.display().scope();

    auto empty = true;
    std::vector<std::pair<float, int>> marks;
    for (int age = 0; age < Scope::length; ++age)
    {
        const auto column = scope.at (age);
        const auto right = width - width * (float) age / (float) Scope::length;
        const auto left = width - width * (float) (age + 1) / (float) Scope::length;
        empty = empty && column.in < 0.001f && column.out < 0.001f;
        if (column.mark >= 0)
            marks.push_back ({ right, column.mark });

        // The colour of the module changing the sound most, stronger the more it does.
        size_t strongest = 0;
        for (size_t b = 1; b < column.acting.size(); ++b)
            if (column.kind[b] >= 0 && column.acting[b] > column.acting[strongest])
                strongest = b;
        const auto strength = column.kind[strongest] >= 0 ? column.acting[strongest] : 0.0f;
        const auto colour = strength < 0.05f ? p.dim
                          : p.dim.interpolatedWith (p.block[(size_t) column.kind[strongest]], juce::jmin (1.0f, 0.35f + strength));

        const auto bar = [&] (float level, juce::Colour c)
        {
            const auto h = juce::jmax (0.5f, juce::jmin (1.0f, level) * reach);
            g.setColour (c);
            g.fillRect (left, centre - h, right - left + 0.4f, h * 2.0f);
        };
        bar (column.out, colour);
        bar (column.in * 0.4f, p.sunk.withAlpha (0.6f)); // the input, inside what came out

        for (size_t b = 0; b < column.acting.size(); ++b)
            if (column.kind[b] >= 0 && column.acting[b] > 0.04f)
            {
                g.setColour (p.block[(size_t) column.kind[b]].withAlpha (juce::jmin (1.0f, 0.3f + column.acting[b])));
                g.fillRect (left, (float) (lanes.getY() + (int) b * (laneHeight + laneGap)), right - left + 0.4f, (float) laneHeight);
            }
    }

    g.setFont (font (Face::Mono, 10.0f));
    for (const auto& [x, number] : marks)
    {
        g.setColour (p.text.withAlpha (0.55f));
        g.fillRect (x - 1.0f, (float) waveArea.getY(), 1.0f, (float) (lanes.getBottom() - waveArea.getY()));
        g.setColour (p.text);
        g.drawText (catalogueNumber (number), juce::Rectangle<float> (x + 3.0f, (float) waveArea.getY(), 70.0f, 12.0f), juce::Justification::centredLeft);
    }

    if (sample != nullptr)
    {
        // The whole sample along the top, with where it's playing. Click to move there.
        const auto overview = area.withHeight (overviewHeight + 4).withTrimmedTop (2);
        const auto buckets = (int) sample->peaks.size();
        const auto columns = area.getWidth();
        g.setColour (p.line);
        for (int x = 0; x < columns; ++x)
        {
            const auto from = x * buckets / columns, to = juce::jmax (from + 1, (x + 1) * buckets / columns);
            const auto peak = *std::max_element (sample->peaks.begin() + from, sample->peaks.begin() + to);
            const auto h = juce::jmax (0.5f, juce::jmin (1.0f, peak) * (float) overview.getHeight() * 0.5f);
            g.fillRect ((float) x, (float) overview.getCentreY() - h, 1.0f, h * 2.0f);
        }
        g.setColour (p.red);
        g.fillRect (juce::roundToInt (processor.display().shownProgress() * width) - 1, overview.getY(), 2, overview.getHeight());

        const auto name = sample->file.getFileName();
        g.setFont (font (Face::Text, 12.0f));
        const auto plate = juce::Rectangle<int> (1, overview.getBottom(), juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name)) + 14, 18);
        g.setColour (p.sunk);
        g.fillRect (plate);
        g.setColour (p.text);
        g.drawText (name, plate, juce::Justification::centred);
    }

    const auto note = [&] (const juce::String& text)
    {
        g.setColour (dropping ? p.text : p.dim);
        g.setFont (labelFont());
        g.drawText (text, area, juce::Justification::centred);
    };
    if (sweep >= 0.0f && sweep <= 1.0f)
    {
        g.setColour (p.red);
        g.fillRect (juce::Rectangle<float> (width * sweep - 1.0f, 0.0f, 2.0f, (float) area.getHeight()));
    }
    g.setColour (dropping ? p.cyan : p.line);
    g.drawRect (area, dropping ? 2 : 1);
    if (dropping)
        note ("DROP TO LOAD");
    else if (processor.isLoading())
        note ("LOADING");
    else if (empty && sample != nullptr && ! processor.isSamplePlaying())
        note ("STOPPED");
    else if (empty && sample == nullptr)
        note ("NO INPUT");
}

void SourceStrip::mouseDown (const juce::MouseEvent& e)
{
    if (processor.usesSample())
        processor.seekSample (juce::jlimit (0.0f, 1.0f, (float) e.x / (float) getWidth()));
}

//==============================================================================

TakeWave::TakeWave (Processor& p) : processor (p)
{
    setTooltip ("Click to play, drag to select, scroll to zoom");
}

void TakeWave::refresh()
{
    auto& take = processor.take();
    if (shown != take.file())
    {
        shown = take.file();
        selection = view = {};
        cut = juce::File {};
    }
    const auto whole = juce::Range<double> (0.0, juce::jmax (0.05, take.seconds()));
    if (take.isRecording())
        view = { 0.0, juce::jmax (10.0, take.seconds()) };
    else
        view = view.isEmpty() ? whole : whole.constrainRange (view);
    repaint();
}

double TakeWave::timeAt (float x) const { return view.getStart() + view.getLength() * x / (double) juce::jmax (1, getWidth()); }
float TakeWave::xOf (double time) const { return (float) ((time - view.getStart()) / juce::jmax (1.0e-6, view.getLength()) * getWidth()); }

bool TakeWave::onSelection (float x) const
{
    return hasSelection() && x >= xOf (selection.getStart()) && x <= xOf (selection.getEnd());
}

void TakeWave::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto area = getLocalBounds();
    g.fillAll (p.sunk);

    auto& take = processor.take();
    if (take.seconds() <= 0.0)
    {
        g.setColour (p.dim);
        g.setFont (labelFont());
        g.drawText ("NO TAKE", area, juce::Justification::centred);
        g.setColour (p.line);
        g.drawRect (area);
        return;
    }

    const auto draw = [&] (juce::Colour colour)
    {
        g.setColour (colour);
        take.waveform().drawChannel (g, area.reduced (1, 3), view.getStart(), view.getEnd(), 0, 1.0f);
    };
    if (hasSelection())
    {
        const auto left = xOf (selection.getStart()), right = xOf (selection.getEnd());
        g.setColour (p.lineStrong);
        g.fillRect (left, 0.0f, right - left, (float) getHeight());
    }
    draw (hasSelection() ? p.text : p.dim);

    if (take.isRecording() || processor.isTakePlaying())
    {
        // What has played fills with red, like Starve's deck.
        const auto x = xOf (take.isRecording() ? take.seconds() : processor.takePosition());
        {
            const juce::Graphics::ScopedSaveState saved (g);
            g.reduceClipRegion (area.withRight (juce::jlimit (0, getWidth(), (int) x)));
            draw (p.red);
        }
        g.setColour (p.red);
        g.fillRect (x - 1.0f, 0.0f, 2.0f, (float) getHeight());
    }
    g.setColour (p.line);
    g.drawRect (area);
}

void TakeWave::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (onSelection (e.position.x) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::IBeamCursor);
}

void TakeWave::mouseDown (const juce::MouseEvent& e)
{
    draggingOut = selecting = false;
    grabbed = timeAt (e.position.x);
}

void TakeWave::mouseDrag (const juce::MouseEvent& e)
{
    if (! processor.hasTake() || draggingOut || (! selecting && e.getDistanceFromDragStart() < 4))
        return;
    if (! selecting && onSelection ((float) e.getMouseDownX()))
    {
        draggingOut = true;
        dragOut();
        return;
    }
    selecting = true;
    selection = juce::Range<double>::between (grabbed, juce::jlimit (0.0, processor.take().seconds(), timeAt (e.position.x)));
    repaint();
}

void TakeWave::mouseUp (const juce::MouseEvent&)
{
    if (selecting)
    {
        selecting = false;
        return;
    }
    if (draggingOut || ! processor.hasTake())
        return;
    if (! selection.contains (grabbed))
        selection = {};
    processor.playTake (grabbed);
}

void TakeWave::mouseDoubleClick (const juce::MouseEvent&)
{
    selection = view = {};
}

void TakeWave::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! processor.hasTake() || view.isEmpty())
        return;
    const auto whole = juce::Range<double> (0.0, juce::jmax (0.05, processor.take().seconds()));
    const auto sideways = std::abs (wheel.deltaX) > std::abs (wheel.deltaY);
    if (sideways || e.mods.isShiftDown())
    {
        view = whole.constrainRange (view - (double) (sideways ? wheel.deltaX : wheel.deltaY) * view.getLength() * 0.5);
    }
    else
    {
        // Zoom around the pointer.
        const auto anchor = timeAt (e.position.x);
        const auto length = juce::jlimit (0.05, whole.getLength(), view.getLength() * std::pow (0.16, (double) wheel.deltaY));
        const auto start = anchor - (anchor - view.getStart()) * length / view.getLength();
        view = whole.constrainRange (juce::Range<double>::withStartAndLength (start, length));
    }
    repaint();
}

void TakeWave::dragOut()
{
    if (! processor.hasTake())
        return;
    auto file = processor.take().file();
    if (hasSelection())
    {
        if (! cut.existsAsFile() || cutRange != selection)
        {
            cut = processor.cutFromTake (selection.getStart(), selection.getEnd());
            cutRange = selection;
        }
        file = cut;
    }
    if (file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

//==============================================================================

DragTile::DragTile (TakeWave& w) : wave (w)
{
    setTooltip ("Drag onto a Live track");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragTile::paint (juce::Graphics& g)
{
    const auto& p = paletteOf (*this);
    const auto over = isMouseOver() && isEnabled();
    if (over)
        g.fillAll (p.text);
    g.setColour (over ? p.text : p.lineStrong);
    g.drawRect (getLocalBounds());
    g.setColour ((over ? p.ground : p.text).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    g.setFont (labelFont());
    g.drawText (wave.hasSelection() ? "DRAG PIECE" : "DRAG TAKE", getLocalBounds(), juce::Justification::centred);
}

void DragTile::mouseDrag (const juce::MouseEvent& e)
{
    if (started || ! isEnabled() || e.getDistanceFromDragStart() < 4)
        return;
    started = true;
    wave.dragOut();
}

} // namespace toil
