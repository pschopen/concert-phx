// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "Controls.h"

namespace ui
{

static constexpr float kStartAngle = juce::MathConstants<float>::pi * 1.25f;
static constexpr float kEndAngle = juce::MathConstants<float>::pi * 2.75f;

// ---------------------------------------------------------------------------
Knob::Knob (juce::RangedAudioParameter& p, int paramId, const juce::String& l)
    : param (p),
      attachment (p, [this] (float v) { value = param.convertTo0to1 (v); repaint(); }),
      pid (paramId),
      label (l)
{
    stepped = ! (pid == fx::kMix || pid == fx::kReverbTime);
    attachment.sendInitialUpdate();
    setRepaintsOnMouseActivity (true);
}

void Knob::setFromRaw (float raw)
{
    raw = juce::jlimit (0.0f, 1.0f, raw);
    float v = raw;
    if (stepped)
        v = fx::normalisedForStep (pid, fx::stepIndex (pid, raw));
    if (std::abs (v - value) > 1e-7f)
        attachment.setValueAsPartOfGesture (param.convertFrom0to1 (v));
}

juce::Rectangle<float> Knob::dialArea() const
{
    auto b = getLocalBounds().toFloat();
    b.removeFromBottom ((subText.isEmpty() ? 0.0f : 15.0f) + 18.0f);
    const float d = juce::jmin (b.getWidth(), b.getHeight()) - 10.0f; // room for the thumb
    return b.withSizeKeepingCentre (d, d);
}

void Knob::paint (juce::Graphics& g)
{
    // "cards" knob: ring with the value arc and a thumb at its end, a disc with the value inside,
    // the name under it (and for Reverb Time the decay you hear)
    auto b = getLocalBounds().toFloat();
    auto subArea = b.removeFromBottom (subText.isEmpty() ? 0.0f : 15.0f);
    auto labelArea = b.removeFromBottom (18.0f);
    const auto c = dialArea();
    const auto centre = c.getCentre();
    const float r = c.getWidth() * 0.5f;
    const float ringW = r > 40.0f ? 5.0f : (r > 26.0f ? 4.0f : 3.5f);
    const bool on = isEnabled();
    const bool hot = on && isMouseOverOrDragging();

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, r, r, 0, kStartAngle, kEndAngle, true);
    g.setColour (col::track);
    g.strokePath (track, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float ang = kStartAngle + value * (kEndAngle - kStartAngle);
    // balance-type controls (Low-Mid, Width) draw their arc from the centre position
    const float from = (pid == fx::kLowMidBalance || pid == fx::kWidth) ? juce::MathConstants<float>::twoPi : kStartAngle;
    const auto ac = on ? (hot ? col::accent.interpolatedWith (col::accent2, 0.35f) : col::accent) : col::textFaint;
    if (std::abs (ang - from) > 0.01f)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, r, r, 0, juce::jmin (from, ang), juce::jmax (from, ang), true);
        g.setColour (ac);
        g.strokePath (arc, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // disc
    const float dr = r - ringW * 0.5f - 5.0f;
    g.setGradientFill (juce::ColourGradient (col::capHi.brighter (hot ? 0.06f : 0.0f), centre.x, centre.y - dr,
                                             col::capLo, centre.x, centre.y + dr, false));
    g.fillEllipse (centre.x - dr, centre.y - dr, 2 * dr, 2 * dr);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), centre.x, centre.y - dr,
                                             juce::Colours::white.withAlpha (0.0f), centre.x, centre.y, false));
    g.drawEllipse (centre.x - dr + 0.5f, centre.y - dr + 0.5f, 2 * dr - 1.0f, 2 * dr - 1.0f, 1.0f); // light edge on top

    // thumb at the end of the arc
    const juce::Point<float> tp (centre.x + r * std::sin (ang), centre.y - r * std::cos (ang));
    const float tr = ringW * 1.1f;
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (juce::Rectangle<float> (2 * tr + 3.0f, 2 * tr + 3.0f).withCentre (tp.translated (0.0f, 1.2f)));
    g.setColour (col::panel);
    g.fillEllipse (juce::Rectangle<float> (2 * tr + 4.0f, 2 * tr + 4.0f).withCentre (tp));
    g.setColour (on ? juce::Colour (0xfff2f4f6) : col::textDim);
    g.fillEllipse (juce::Rectangle<float> (2 * tr, 2 * tr).withCentre (tp));

    // value inside the disc
    if (editor == nullptr)
    {
        juce::String txt = displayOverride ? displayOverride (value) : juce::String (fx::displayText (pid, value));
        if (txt.startsWithChar ('-'))
            txt = juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + txt.substring (1); // a real minus sign
        g.setFont (r > 40.0f ? fontMedium (17.0f) : fontMedium (r > 26.0f ? 12.5f : 11.0f));
        g.setColour (dragging ? col::accent2 : (on ? col::text : col::textDim));
        g.drawFittedText (txt, juce::Rectangle<float> (dr * 1.8f, 18.0f).withCentre (centre).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

    // name, and the second line
    g.setFont (capsFont (8.5f));
    g.setColour (labelColour);
    g.drawFittedText (label.toUpperCase(), labelArea.toNearestInt(), juce::Justification::centred, 1);
    if (subText.isNotEmpty())
    {
        g.setFont (fontMedium (10.5f));
        g.setColour (on ? col::accent : col::textFaint);
        g.drawFittedText (subText, subArea.toNearestInt(), juce::Justification::centredTop, 1);
    }
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (! isEnabled())
        return;
    if (e.mods.isAltDown())
    {
        attachment.setValueAsCompleteGesture (param.convertFrom0to1 (fx::paramInfo (pid).defaultValue));
        return;
    }
    dragging = true;
    dragRaw = value;
    lastDragY = 0;
    grabbedAt = e.source.getScreenPosition();
    attachment.beginGesture();
    e.source.enableUnboundedMouseMovement (true);
    repaint();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    const float fine = (e.mods.isCommandDown() || e.mods.isCtrlDown()) ? 0.1f : 1.0f;
    const int y = e.getDistanceFromDragStartY();
    dragRaw = juce::jlimit (0.0f, 1.0f, dragRaw - (float) (y - lastDragY) * fine / 220.0f);
    lastDragY = y;
    setFromRaw (dragRaw);
}

void Knob::mouseUp (const juce::MouseEvent& e)
{
    if (dragging)
    {
        attachment.endGesture();
        e.source.enableUnboundedMouseMovement (false);
        // the hidden cursor still travels on some systems (Linux) and JUCE only puts it back
        // inside the knob, so return it to exactly where the drag started
        auto source = e.source; // setScreenPosition is not const
        source.setScreenPosition (grabbedAt);
    }
    dragging = false;
    repaint();
}

void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! isEnabled())
        return;
    editor = std::make_unique<juce::TextEditor>();
    addAndMakeVisible (*editor);
    editor->setBounds (juce::Rectangle<float> (juce::jmax (52.0f, dialArea().getWidth() * 0.8f), 20.0f).withCentre (dialArea().getCentre()).toNearestInt());
    editor->setJustification (juce::Justification::centred);
    editor->setFont (font (11.5f));
    editor->setIndents (2, 3);
    editor->setText (fx::displayText (pid, value), false);
    editor->selectAll();
    editor->grabKeyboardFocus();
    const juce::Component::SafePointer<Knob> self (this);
    auto finish = [this, self] (bool apply)
    {
        if (editor == nullptr) return;
        if (apply)
        {
            const float v = fx::normalisedFromText (pid, editor->getText().toStdString());
            if (v >= 0.0f)
                attachment.setValueAsCompleteGesture (param.convertFrom0to1 (v));
        }
        juce::MessageManager::callAsync ([self] { if (self != nullptr) { self->editor.reset(); self->repaint(); } });
    };
    editor->onReturnKey = [finish] { finish (true); };
    editor->onEscapeKey = [finish] { finish (false); };
    editor->onFocusLost = [finish] { finish (true); };
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! isEnabled())
        return;
    float step = stepped ? 1.0f / (float) juce::jmax (1, fx::numSteps (pid) - 1) : 0.01f;
    if (e.mods.isCommandDown()) step *= 0.25f;
    const float dir = (w.deltaY != 0 ? w.deltaY : w.deltaX) > 0 ? 1.0f : -1.0f;
    attachment.beginGesture();
    setFromRaw (value + dir * step * (stepped ? 1.0001f : 1.0f));
    attachment.endGesture();
}

// ---------------------------------------------------------------------------
StepSwitch::StepSwitch (juce::RangedAudioParameter& p, int paramId, juce::StringArray l, const juce::String& cap)
    : param (p),
      attachment (p, [this] (float v) { value = param.convertTo0to1 (v); repaint(); }),
      pid (paramId), labels (std::move (l)), caption (cap)
{
    attachment.sendInitialUpdate();
}

juce::Rectangle<float> StepSwitch::trackArea() const
{
    // the pill in the lower part of the field, as far from the edges as from the bottom
    auto b = getLocalBounds().toFloat().reduced (12.0f, 0.0f);
    return b.withTop (b.getBottom() - 12.0f - 28.0f).withHeight (28.0f);
}

int StepSwitch::positionFor (float x) const
{
    auto t = trackArea();
    const float rel = (x - t.getX()) / t.getWidth();
    return juce::jlimit (0, labels.size() - 1, (int) (rel * (float) labels.size()));
}

void StepSwitch::paint (juce::Graphics& g)
{
    // segmented pill, the caption above it
    const int n = labels.size();
    const int idx = fx::stepIndex (pid, value);
    const bool on = isEnabled();
    // a dark field with the caption in the corner, like the displays next to it
    drawPanel (g, getLocalBounds().toFloat(), 10.0f, false);
    g.setFont (capsFont (8.5f));
    g.setColour (col::lcd.withAlpha (0.75f));
    g.drawText (caption.toUpperCase(), getLocalBounds().toFloat().reduced (14.0f, 7.0f).removeFromTop (12.0f), juce::Justification::topLeft);

    auto t = trackArea();
    g.setColour (col::panelLight);
    g.fillRoundedRectangle (t, t.getHeight() * 0.5f);
    const float w = t.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        auto seg = juce::Rectangle<float> (t.getX() + (float) i * w, t.getY(), w, t.getHeight());
        if (i == idx)
        {
            g.setColour (on ? col::accentSoft : col::chip);
            g.fillRoundedRectangle (seg.reduced (2.0f), (t.getHeight() - 4.0f) * 0.5f);
        }
        g.setFont (font (n > 3 ? 10.5f : 11.5f));
        g.setColour (i == idx ? (on ? col::accent : col::text) : col::textDim);
        g.drawFittedText (labels[i], seg.toNearestInt(), juce::Justification::centred, 1);
    }
}

void StepSwitch::mouseDown (const juce::MouseEvent& e)
{
    const int p = positionFor ((float) e.x);
    attachment.setValueAsCompleteGesture (param.convertFrom0to1 (fx::normalisedForStep (pid, p)));
}

void StepSwitch::mouseDrag (const juce::MouseEvent& e) { mouseDown (e); }

// ---------------------------------------------------------------------------
FilterTypeButtons::FilterTypeButtons (juce::RangedAudioParameter& p, juce::RangedAudioParameter* eqOn)
    : param (p), eqOnParam (eqOn), attachment (p, [this] (float v) { value = param.convertTo0to1 (v); repaint(); })
{
    attachment.sendInitialUpdate();
}

juce::Rectangle<float> FilterTypeButtons::cell (int i) const
{
    // 2 x 2: LP 6, LP 12 / HP 6, HP 12
    const float w = (float) getWidth() * 0.5f, h = (float) getHeight() * 0.5f;
    return { (float) (i % 2) * w, (float) (i / 2) * h, w, h };
}

int FilterTypeButtons::indexAt (juce::Point<float> p) const
{
    for (int i = 0; i < 4; ++i)
        if (cell (i).contains (p))
            return i;
    return 0;
}

juce::String FilterTypeButtons::getTooltipFor (int i) const
{
    static const char* t[] = { "Cut filter of the EQ: low-pass, gentle (6 dB per octave)", "Cut filter of the EQ: low-pass, steep (12 dB per octave)",
                               "Cut filter of the EQ: high-pass, gentle (6 dB per octave)", "Cut filter of the EQ: high-pass, steep (12 dB per octave)" };
    return t[juce::jlimit (0, 3, i)];
}

void FilterTypeButtons::paint (juce::Graphics& g)
{
    static const char* names[] = { "LP 6", "LP 12", "HP 6", "HP 12" };
    const int sel = fx::stepIndex (fx::kFilterType, value);
    for (int i = 0; i < 4; ++i)
    {
        auto r = cell (i).reduced (3.0f);
        const bool on = i == sel;
        auto c = on ? col::accentSoft : col::panelLight;
        if (i == hover && ! on) c = c.brighter (0.06f);
        g.setColour (c);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setFont (font (11.0f, on));
        g.setColour (on ? (isEnabled() ? col::accent : col::text) : col::textDim);
        g.drawText (names[i], r, juce::Justification::centred);
    }
}

void FilterTypeButtons::mouseDown (const juce::MouseEvent& e)
{
    if (eqOnParam != nullptr && eqOnParam->getValue() < 0.5f)
    {
        // switched off: a click on a type switches the EQ on, so the change is audible
        eqOnParam->beginChangeGesture();
        eqOnParam->setValueNotifyingHost (1.0f);
        eqOnParam->endChangeGesture();
    }
    attachment.setValueAsCompleteGesture (param.convertFrom0to1 (fx::normalisedForStep (fx::kFilterType, indexAt (e.position))));
}

void FilterTypeButtons::mouseMove (const juce::MouseEvent& e)
{
    hover = indexAt (e.position);
    repaint();
}

} // namespace ui
