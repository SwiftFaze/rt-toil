#pragma once

#include "Controls.h"
#include "Processor.h"

namespace toil
{

// The settings page, over everything between the head and the deck: how Random builds a
// sound, which blocks it may use, and where takes go. Every change is saved at once, for
// every instance. The gear opens and closes it, or Escape.
class SettingsPage : public juce::Component
{
public:
    explicit SettingsPage (Processor&);

    void show();                   // reads the settings as they are now
    std::function<void()> onClose; // Escape

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    // "− 2 +  TO  − 5 +": a range of whole numbers, low never above high.
    class Range : public juce::Component,
                  public juce::SettableTooltipClient
    {
    public:
        Range (int lowest, int highest, const juce::String& what);
        void set (int low, int high);
        int low() const { return from; }
        int high() const { return to; }
        std::function<void()> onChange;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void change (int newFrom, int newTo);
        void refresh();
        const int lowest, highest;
        int from = 0, to = 0;
        IconButton lowerFrom, raiseFrom, lowerTo, raiseTo;
    };

    // A block kind Random may use: its colour's square, filled while it may.
    class KindToggle : public juce::Button
    {
    public:
        explicit KindToggle (Block);
        const Block type;

    private:
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    void save();
    void refreshTakes();

    Processor& processor;
    Range blocks, modulators;
    Segments movement;
    OutlineButton pickMorph, pickTime, pickCables, defaults;
    std::vector<std::unique_ptr<KindToggle>> kinds;
    OutlineButton changeFolder, openFolder;
    juce::String takesPath;
    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace toil
