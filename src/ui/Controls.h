// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once

#include "Theme.h"
#include "dsp/Params.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace ui
{

// Rotary knob bound to a parameter. Drag up/down; Cmd/Ctrl-drag = fine;
// Alt-click = default; double-click = type a value.
class Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob (juce::RangedAudioParameter& p, int paramId, const juce::String& label);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void setLabelColour (juce::Colour c) { labelColour = c; repaint(); }
    void setDisplayOverride (std::function<juce::String (float)> f) { displayOverride = std::move (f); }
    // optional dim second line under the value (Reverb Time: the decay you hear)
    void setSubText (const juce::String& s)
    {
        if (s != subText) { subText = s; repaint(); }
    }

private:
    void setFromRaw (float raw);
    juce::Rectangle<float> dialArea() const;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    int pid;
    juce::String label;
    float value = 0.0f, dragRaw = 0.0f;
    bool stepped = true, dragging = false;
    int lastDragY = 0;
    juce::Point<float> grabbedAt; // screen position of the cursor when the drag started
    juce::Colour labelColour = col::textDim;
    std::function<juce::String (float)> displayOverride;
    juce::String subText;
    std::unique_ptr<juce::TextEditor> editor;
};

// Multi-position switch (Reverb Type, Width)
class StepSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    StepSwitch (juce::RangedAudioParameter& p, int paramId, juce::StringArray labels, const juce::String& caption);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    int positionFor (float x) const;
    juce::Rectangle<float> trackArea() const;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
    int pid;
    juce::StringArray labels;
    juce::String caption;
    float value = 0.0f;
};

// Output filter type: four graphic buttons (LP 6, LP 12, HP 6, HP 12)
class FilterTypeButtons : public juce::Component, public juce::TooltipClient
{
public:
    // eqOn (optional): switched on when a type is clicked, so the change is audible
    FilterTypeButtons (juce::RangedAudioParameter& p, juce::RangedAudioParameter* eqOn = nullptr);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    juce::String getTooltipFor (int i) const;
    juce::String getTooltip() override { return hover >= 0 ? getTooltipFor (hover) : juce::String(); }
    int indexAt (juce::Point<float>) const;
    juce::Rectangle<float> cell (int i) const;

private:
    juce::RangedAudioParameter& param;
    juce::RangedAudioParameter* eqOnParam;
    juce::ParameterAttachment attachment;
    float value = 0.0f;
    int hover = -1;
};

} // namespace ui

namespace ui
{
// Small round button that draws a magnifier
class SearchButton : public juce::Button
{
public:
    SearchButton() : juce::Button ("search") {}
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        // magnifier only; green while the search field is open
        auto r = getLocalBounds().toFloat();
        g.setColour (getToggleState() || down ? col::accent : (over ? col::text : col::textDim));
        const float rr = juce::jmin (r.getWidth(), r.getHeight()) * 0.2f;
        const auto c = r.getCentre().translated (-1.5f, -1.5f);
        g.drawEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr, 1.5f);
        g.drawLine (c.x + rr * 0.72f, c.y + rr * 0.72f, c.x + rr * 1.75f, c.y + rr * 1.75f, 1.6f);
    }
};
} // namespace ui
