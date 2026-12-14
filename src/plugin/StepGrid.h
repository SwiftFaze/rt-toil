#pragma once

#include "PluginProcessor.h"

#include <functional>
#include <set>

namespace skitter
{

// Writes one parameter in plain units as a complete, host-visible edit.
void setParameter (juce::AudioProcessorValueTreeState&, const juce::String& id, float value);

// The effect palette, the step row, and the X, Y and Chance lanes beneath it.
class StepGrid : public juce::Component
{
public:
    explicit StepGrid (SkitterProcessor&);

    std::function<void (const juce::String&)> onHint;

    void refresh(); // call regularly from a timer; repaints only when something changed

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    static constexpr int gutter = 92, paletteHeight = 30, height = 290;

private:
    enum class Row { none, fx, x, y, chance };

    juce::Rectangle<int> paletteCell (int fx) const;
    juce::Rectangle<int> rowBounds (Row) const;
    juce::Rectangle<int> cell (Row, int step) const;
    Row rowAt (juce::Point<int>) const;
    int stepAt (int x) const;

    void edit (Row, int step, float value);
    void dragTo (juce::Point<int>);
    void updateHint();
    juce::String describeStep (int step) const;
    Fx soundingFx (int step) const; // looks back through Hold
    Fx labelledFx() const;

    void paintPalette (juce::Graphics&) const;
    void paintStep (juce::Graphics&, int step) const;
    void paintLane (juce::Graphics&, Row, int step, float value) const;

    SkitterProcessor& processor;
    ParameterReader reader;
    EngineParams shown;
    int playingStep = -1;

    Fx brush = Fx::Stutter;
    float paintValue = 0.0f;
    Row dragRow = Row::none;
    int hoverStep = -1, hoverPalette = -1;
    std::set<juce::RangedAudioParameter*> gestures;
};

} // namespace skitter
