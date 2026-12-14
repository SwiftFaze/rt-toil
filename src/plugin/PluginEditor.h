#pragma once

#include "PluginProcessor.h"
#include "StepGrid.h"
#include "Style.h"

#include <functional>
#include <memory>
#include <vector>

namespace skitter
{

class ScopeView : public juce::Component
{
public:
    explicit ScopeView (const Scope& s) : scope (s)
    {
        setOpaque (true);
        setInterceptsMouseClicks (false, false);
    }
    void paint (juce::Graphics&) override;

private:
    const Scope& scope;
};

// A knob that names itself, and explains itself in the hint line when hovered.
class Knob : public juce::Component
{
public:
    using HintCallback = std::function<void (const juce::String&)>;

    Knob (juce::AudioProcessorValueTreeState&, const juce::String& id, juce::String title,
          juce::String hint, HintCallback);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { onHint (hint); }
    void mouseExit (const juce::MouseEvent&) override  { onHint ({}); }

private:
    juce::String title, hint;
    HintCallback onHint;
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// Everything, laid out at one fixed size. The editor scales it to fit the window.
class MainPanel : public juce::Component, private juce::Timer
{
public:
    explicit MainPanel (SkitterProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int width = 980, height = 600;

private:
    void timerCallback() override;
    void addKnob (const char* id, const char* title, const char* text);
    void showHint (const juce::String&);
    void applyPreset (int index);
    void scramble();
    void clear();

    SkitterProcessor& processor;
    ScopeView scopeView;
    StepGrid grid;
    juce::ComboBox presetBox;
    juce::TextButton scrambleButton { "Scramble pattern" }, seedButton { "New seed" }, clearButton { "Clear" };
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::String hint;
};

class SkitterEditor : public juce::AudioProcessorEditor
{
public:
    explicit SkitterEditor (SkitterProcessor&);
    ~SkitterEditor() override;
    void resized() override;

private:
    SkitterLookAndFeel lookAndFeel;
    MainPanel panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SkitterEditor)
};

// Applies a factory preset to every parameter it covers.
void loadPreset (juce::AudioProcessorValueTreeState&, int index);

} // namespace skitter
