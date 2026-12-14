#include "PluginEditor.h"

#include "Presets.h"

namespace skitter
{

void loadPreset (juce::AudioProcessorValueTreeState& state, int index)
{
    const auto& preset = factoryPresets()[(size_t) index];
    setParameter (state, ids::rate, (float) preset.rate);
    setParameter (state, ids::length, (float) preset.length);
    setParameter (state, ids::swing, preset.swing);
    setParameter (state, ids::chaos, preset.chaos);
    setParameter (state, ids::evolve, preset.evolve);
    setParameter (state, ids::feedback, preset.feedback);
    setParameter (state, ids::drive, preset.drive);
    setParameter (state, ids::smooth, preset.smoothMs);
    setParameter (state, ids::mix, preset.mix);

    using Field = ids::StepField;
    for (int i = 0; i < maxSteps; ++i)
    {
        const auto step = (size_t) i < preset.steps.size() ? preset.steps[(size_t) i] : StepSpec {};
        setParameter (state, ids::step (i, Field::fx), (float) step.fx);
        setParameter (state, ids::step (i, Field::x), step.x);
        setParameter (state, ids::step (i, Field::y), step.y);
        setParameter (state, ids::step (i, Field::chance), step.chance);
    }
}

//== Scope

void ScopeView::paint (juce::Graphics& g)
{
    g.fillAll (style::ink);
    const auto middle = (float) getHeight() * 0.5f;
    const auto columnWidth = (float) getWidth() / (float) Scope::columns;

    for (int age = 0; age < Scope::columns; ++age)
    {
        const auto column = scope.read (age);
        const auto x = (float) getWidth() - (float) (age + 1) * columnWidth;
        if (column.stepStart)
        {
            g.setColour (style::inkFaint);
            g.fillRect (x, 0.0f, 1.0f, (float) getHeight());
        }
        const auto h = juce::jmax (0.5f, juce::jmin (1.0f, column.peak) * (middle - 4.0f));
        g.setColour (column.fx == Fx::None ? style::panel : style::fxColour (column.fx));
        g.fillRect (x, middle - h, columnWidth * 0.75f, h * 2.0f);
    }
}

//== Knob

Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, juce::String newTitle,
            juce::String newHint, HintCallback callback)
    : title (std::move (newTitle)), hint (std::move (newHint)), onHint (std::move (callback)),
      attachment (state, id, slider)
{
    addAndMakeVisible (slider);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    slider.addMouseListener (this, true);
    if (auto* parameter = state.getParameter (id))
        slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (style::ink);
    g.setFont (style::font (14.0f, true));
    g.drawText (title, getLocalBounds().removeFromTop (18), juce::Justification::centred);
}

void Knob::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (18)); }

//== Panel

MainPanel::MainPanel (SkitterProcessor& p) : processor (p), scopeView (p.getScope()), grid (p)
{
    addAndMakeVisible (scopeView);
    addAndMakeVisible (grid);
    grid.onHint = [this] (const juce::String& text) { showHint (text); };

    presetBox.setTextWhenNothingSelected ("Load a preset");
    for (size_t i = 0; i < factoryPresets().size(); ++i)
        presetBox.addItem (factoryPresets()[i].name, (int) i + 1);
    presetBox.onChange = [this]
    {
        if (const auto id = presetBox.getSelectedId(); id > 0)
            applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);

    scrambleButton.onClick = [this] { scramble(); };
    clearButton.onClick = [this] { clear(); };
    seedButton.onClick = [this]
    {
        setParameter (processor.state, ids::seed, (float) juce::Random::getSystemRandom().nextInt (maxSeed + 1));
    };
    for (auto* button : { &scrambleButton, &seedButton, &clearButton })
        addAndMakeVisible (button);

    addKnob (ids::rate, "Rate", "Length of one step.");
    addKnob (ids::length, "Length", "Steps before the pattern loops. Try 7, 11 or 13 against a 4/4 beat.");
    addKnob (ids::swing, "Swing", "Delays every second step.");
    addKnob (ids::seed, "Seed", "Picks the dice behind Chance, Chaos and every random effect. Same seed, same result.");
    addKnob (ids::chaos, "Chaos", "Chance that a step is swapped for a random effect with random settings.");
    addKnob (ids::evolve, "Evolve", "0 % repeats the same dice every loop. 100 % rolls new ones each time round.");
    addKnob (ids::feedback, "Feedback", "Records the glitched sound back into the buffer, so glitches eat glitches.");
    addKnob (ids::drive, "Drive", "Saturates glitched steps only. Clean steps stay clean.");
    addKnob (ids::smooth, "Smooth", "Fades the joins between slices. Turn it to 0 ms for raw clicks.");
    addKnob (ids::midiY, "MIDI Y", "Y value for effects played from MIDI notes. Velocity sets X.");
    addKnob (ids::mix, "Mix", "Blend between the dry input and the glitched sound.");
    addKnob (ids::output, "Output", "Final level.");

    setSize (width, height);
    startTimerHz (30);
}

void MainPanel::addKnob (const char* id, const char* title, const char* text)
{
    knobs.push_back (std::make_unique<Knob> (processor.state, id, title, text,
                                             [this] (const juce::String& t) { showHint (t); }));
    addAndMakeVisible (*knobs.back());
}

void MainPanel::showHint (const juce::String& text)
{
    if (hint == text)
        return;
    hint = text;
    repaint();
}

void MainPanel::timerCallback()
{
    scopeView.repaint();
    grid.refresh();
}

void MainPanel::applyPreset (int index) { loadPreset (processor.state, index); }

void MainPanel::scramble()
{
    using Field = ids::StepField;
    auto& random = juce::Random::getSystemRandom();
    for (int i = 0; i < maxSteps; ++i)
    {
        // Leave about 40 % clean: glitches need something intact to contrast with.
        const auto roll = random.nextFloat();
        const auto fx = roll < 0.4f ? Fx::None
                      : roll < 0.5f ? Fx::Hold
                                    : (Fx) (firstAudibleFx + random.nextInt (numAudibleFx));
        setParameter (processor.state, ids::step (i, Field::fx), (float) fx);
        setParameter (processor.state, ids::step (i, Field::x), random.nextFloat());
        setParameter (processor.state, ids::step (i, Field::y), random.nextFloat());
        setParameter (processor.state, ids::step (i, Field::chance), random.nextFloat() < 0.7f ? 1.0f : 0.5f);
    }
}

void MainPanel::clear()
{
    for (int i = 0; i < maxSteps; ++i)
        setParameter (processor.state, ids::step (i, ids::StepField::fx), (float) Fx::None);
    presetBox.setSelectedId (0, juce::dontSendNotification);
}

void MainPanel::paint (juce::Graphics& g)
{
    g.fillAll (style::panel);

    g.setColour (style::ink);
    g.setFont (style::font (30.0f, true));
    g.drawText ("Skitter", 16, 8, 160, 34, juce::Justification::centredLeft);

    g.setColour (style::inkSoft);
    g.setFont (style::font (15.0f));
    g.drawText (hint.isEmpty() ? "Pick an effect, then paint it on the steps. Drag in the lanes to shape it." : hint,
                16, 454, width - 32, 22, juce::Justification::centredLeft);

    g.setColour (style::line);
    g.fillRect (16, 482, width - 32, 1);
}

void MainPanel::resized()
{
    auto area = getLocalBounds().reduced (16, 0);

    auto header = area.removeFromTop (50).withSizeKeepingCentre (area.getWidth(), 28);
    clearButton.setBounds (header.removeFromRight (70));
    header.removeFromRight (8);
    seedButton.setBounds (header.removeFromRight (90));
    header.removeFromRight (8);
    scrambleButton.setBounds (header.removeFromRight (130));
    header.removeFromRight (8);
    presetBox.setBounds (header.removeFromRight (200));

    scopeView.setBounds (area.removeFromTop (100));
    area.removeFromTop (12);
    grid.setBounds (area.removeFromTop (StepGrid::height));

    const juce::Rectangle<int> row { 16, 492, width - 32, 96 };
    const auto count = (int) knobs.size();
    for (int i = 0; i < count; ++i)
    {
        const auto left = row.getWidth() * i / count, right = row.getWidth() * (i + 1) / count;
        knobs[(size_t) i]->setBounds (row.getX() + left, row.getY(), right - left, row.getHeight());
    }
}

//== Editor

SkitterEditor::SkitterEditor (SkitterProcessor& p) : AudioProcessorEditor (p), panel (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (panel);
    panel.sendLookAndFeelChange(); // the knobs' value boxes copied their colours before this was set
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) MainPanel::width / MainPanel::height);
    setResizeLimits (MainPanel::width * 3 / 4, MainPanel::height * 3 / 4, MainPanel::width * 2, MainPanel::height * 2);
    setSize (MainPanel::width, MainPanel::height);
}

SkitterEditor::~SkitterEditor() { setLookAndFeel (nullptr); }

void SkitterEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) MainPanel::width));
}

} // namespace skitter
