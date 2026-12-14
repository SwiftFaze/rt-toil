#include "Style.h"

namespace skitter
{

SkitterLookAndFeel::SkitterLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, style::ink);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, style::ink.withAlpha (0.25f));
    setColour (juce::Label::textColourId, style::ink);
    setColour (juce::Label::textWhenEditingColourId, style::ink);
    setColour (juce::TextEditor::textColourId, style::ink);
    setColour (juce::TextEditor::highlightedTextColourId, style::ink);
    setColour (juce::TextEditor::focusedOutlineColourId, style::ink);
    setColour (juce::CaretComponent::caretColourId, style::ink);
    setColour (juce::TextButton::textColourOffId, style::ink);
    setColour (juce::TextButton::textColourOnId, style::ink);
    setColour (juce::ComboBox::textColourId, style::ink);
    setColour (juce::PopupMenu::backgroundColourId, style::panel);
    setColour (juce::PopupMenu::textColourId, style::ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, style::ink);
    setColour (juce::PopupMenu::highlightedTextColourId, style::panel);
}

void SkitterLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                                           float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto centre = area.getCentre();
    const auto radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 4.0f;
    const auto angle = startAngle + position * (endAngle - startAngle);

    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
    g.setColour (style::line);
    g.strokePath (track, juce::PathStrokeType (5.0f));
    g.setColour (style::ink);
    g.strokePath (value, juce::PathStrokeType (5.0f));

    const auto inner = centre.getPointOnCircumference (radius * 0.25f, angle);
    const auto outer = centre.getPointOnCircumference (radius + 2.5f, angle);
    g.setColour (slider.isMouseOverOrDragging() ? style::fxColour (Fx::Stutter) : style::ink);
    g.drawLine ({ inner, outer }, 3.0f);
}

void SkitterLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                               bool over, bool down)
{
    const auto area = button.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? style::line : over ? style::panelDark : style::panel);
    g.fillRect (area);
    g.setColour (style::ink);
    g.drawRect (area, 1.0f);
}

void SkitterLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                       int, int, int, int, juce::ComboBox& box)
{
    const auto area = juce::Rectangle<int> (width, height).toFloat().reduced (0.5f);
    g.setColour (box.isMouseOver (true) ? style::panelDark : style::panel);
    g.fillRect (area);
    g.setColour (style::ink);
    g.drawRect (area, 1.0f);

    juce::Path arrow;
    const auto cx = (float) width - 14.0f, cy = (float) height * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.5f, cx + 4.0f, cy - 2.5f, cx, cy + 3.0f);
    g.fillPath (arrow);
}

} // namespace skitter
