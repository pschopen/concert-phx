// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "Theme.h"

namespace ui
{

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius, bool raised)
{
    if (raised)
    {
        // card: soft shadow below, flat fill
        juce::Path p;
        p.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 18, { 0, 6 }).drawForPath (g, p);
        g.setColour (col::panel);
        g.fillPath (p);
        return;
    }
    // display field inside a card
    g.setColour (col::glass);
    g.fillRoundedRectangle (r, radius);
}

void drawGear (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    // a gear: eight teeth around a ring, a hole in the middle
    const auto ctr = r.getCentre();
    const float ro = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f, ri = ro * 0.74f, hole = ro * 0.36f;
    const int teeth = 8;
    juce::Path p;
    for (int i = 0; i < teeth; ++i)
    {
        const float a0 = juce::MathConstants<float>::twoPi * (float) i / (float) teeth;
        const float step = juce::MathConstants<float>::twoPi / (float) teeth;
        const float pts[4][2] = { { a0 - step * 0.30f, ri }, { a0 - step * 0.17f, ro }, { a0 + step * 0.17f, ro }, { a0 + step * 0.30f, ri } };
        for (int k = 0; k < 4; ++k)
        {
            const float x = ctr.x + pts[k][1] * std::sin (pts[k][0]), y = ctr.y - pts[k][1] * std::cos (pts[k][0]);
            if (i == 0 && k == 0) p.startNewSubPath (x, y);
            else p.lineTo (x, y);
        }
        // the rim between this tooth and the next
        p.addCentredArc (ctr.x, ctr.y, ri, ri, 0.0f, a0 + step * 0.30f, a0 + step * 0.70f, false);
    }
    p.closeSubPath();
    p.addEllipse (ctr.x - hole, ctr.y - hole, 2 * hole, 2 * hole);
    p.setUsingNonZeroWinding (false);
    g.setColour (c);
    g.fillPath (p);
}

void drawLed (juce::Graphics& g, juce::Point<float> c, bool on, float size)
{
    auto r = juce::Rectangle<float> (size, size).withCentre (c);
    if (on)
    {
        g.setColour (col::accent.withAlpha (0.35f));
        g.fillEllipse (r.expanded (3.0f));
    }
    g.setColour (on ? col::accent2.interpolatedWith (col::accent, 0.6f) : col::ledOff);
    g.fillEllipse (r);
}

void drawFaceplate (juce::Graphics& g, juce::Rectangle<float> face)
{
    // brushed metal strip as on the Concert7 faceplate
    g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, face.getY(), col::bgBottom, 0.0f, face.getBottom(), false));
    g.fillRect (face);
    juce::Random rng (7);
    for (float y = face.getY(); y < face.getBottom(); y += 2.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.012f + 0.012f * rng.nextFloat()));
        g.fillRect (face.getX(), y, face.getWidth(), 1.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRect (face.getX(), face.getY(), face.getWidth(), 1.0f);
    g.setColour (juce::Colours::black);
    g.fillRect (face.getX(), face.getBottom() - 2.0f, face.getWidth(), 2.0f);
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float r)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6c727b), c.x - r, c.y - r, juce::Colour (0xff24272c), c.x + r, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colour (0xff0d0f12));
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.0f);
    juce::Path slot;
    slot.addRectangle (-r * 0.75f, -r * 0.13f, r * 1.5f, r * 0.26f);
    g.setColour (juce::Colour (0xff15171a));
    g.fillPath (slot, juce::AffineTransform::rotation (0.6f).translated (c));
}

LookAndFeel::LookAndFeel()
{
   #if JUCE_MAC || JUCE_WINDOWS
    setDefaultSansSerifTypefaceName (kTypeface);
   #endif
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::textDim);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::accentSoft);
    setColour (juce::PopupMenu::highlightedTextColourId, col::accent2);
    setColour (juce::PopupMenu::headerTextColourId, col::accent);
    setColour (juce::TextButton::textColourOffId, col::textDim);
    setColour (juce::TextButton::textColourOnId, col::text);
    setColour (juce::TextEditor::backgroundColourId, col::glass);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::highlightColourId, col::accentDeep);
    setColour (juce::TextEditor::backgroundColourId, col::glass);
    setColour (juce::TextEditor::outlineColourId, col::panelEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
    setColour (juce::CaretComponent::caretColourId, col::accent);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack); // lists sit on a rounded field
    setColour (juce::ListBox::textColourId, col::text);
    setColour (juce::ScrollBar::thumbColourId, col::textDim.withAlpha (0.5f));
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::ToggleButton::textColourId, col::text);
    setColour (juce::ToggleButton::tickColourId, col::accent);
    setColour (juce::AlertWindow::backgroundColourId, col::panel);
    setColour (juce::AlertWindow::textColourId, col::text);
    setColour (juce::AlertWindow::outlineColourId, col::panelEdge);
    setColour (juce::ResizableWindow::backgroundColourId, col::background);
}

namespace
{
void drawIcon (juce::Graphics& g, const juce::String& icon, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c);
    const auto ctr = r.getCentre();
    const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.34f;
    const juce::PathStrokeType stroke (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path p;
    if (icon == "gear")
    {
        drawGear (g, juce::Rectangle<float> (s * 1.6f, s * 1.6f).withCentre (ctr), c);
        return;
    }
    if (icon == "star" || icon == "starOn")
    {
        juce::Path st;
        for (int i = 0; i < 10; ++i)
        {
            const float rr = i % 2 == 0 ? s * 0.92f : s * 0.42f;
            const float a = -juce::MathConstants<float>::halfPi + (float) i * juce::MathConstants<float>::pi / 5.0f;
            const float x = ctr.x + rr * std::cos (a), y = ctr.y + rr * std::sin (a);
            if (i == 0) st.startNewSubPath (x, y); else st.lineTo (x, y);
        }
        st.closeSubPath();
        if (icon == "starOn") { g.setColour (col::accent); g.fillPath (st); }
        else g.strokePath (st, juce::PathStrokeType (1.15f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    if (icon == "left" || icon == "right")
    {
        const float d = icon == "left" ? -1.0f : 1.0f, h = s * 0.95f;
        p.startNewSubPath (ctr.x - d * h * 0.5f, ctr.y - h);
        p.lineTo (ctr.x + d * h * 0.5f, ctr.y);
        p.lineTo (ctr.x - d * h * 0.5f, ctr.y + h);
    }
    else if (icon == "search")
    {
        const float rr = s * 0.85f;
        p.addEllipse (ctr.x - rr - 1.5f, ctr.y - rr - 1.5f, 2 * rr, 2 * rr);
        p.startNewSubPath (ctr.x + rr * 0.55f, ctr.y + rr * 0.55f);
        p.lineTo (ctr.x + rr * 1.5f, ctr.y + rr * 1.5f);
    }
    else if (icon == "zoom" || icon == "unzoom")
    {
        const float k = s * 0.45f, o = icon == "zoom" ? s : s * 0.55f;
        for (int sx : { -1, 1 })
            for (int sy : { -1, 1 })
            {
                const float x = ctr.x + (float) sx * o, y = ctr.y + (float) sy * o;
                p.startNewSubPath (x, y - (float) sy * k);
                p.lineTo (x, y);
                p.lineTo (x - (float) sx * k, y);
            }
    }
    g.strokePath (p, stroke);
}
} // namespace

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    const auto& props = b.getProperties();

    if (props.contains ("icon"))
        return; // icons only change colour

    if (props["seg"])
    {
        // part of a segmented pill (the card draws the pill): only a soft hover
        if ((over || down) && b.isEnabled())
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.07f : 0.04f));
            g.fillRoundedRectangle (r.reduced (2.0f, 3.0f), 12.0f);
        }
        return;
    }
    if (props["vtab"])
    {
        // vertical page tab: the chosen one green-tinted with a bar on the left
        if (on)
        {
            g.setColour (col::accentSoft);
            g.fillRoundedRectangle (r, 10.0f);
            g.setColour (col::accent);
            g.fillRoundedRectangle (juce::Rectangle<float> (r.getX(), r.getCentreY() - 8.0f, 3.0f, 16.0f), 1.5f);
        }
        else if (over)
        {
            g.setColour (juce::Colours::white.withAlpha (0.03f));
            g.fillRoundedRectangle (r, 10.0f);
        }
        return;
    }
    if (props["pill"])
    {
        // small round switch (EQ on / off): green-tinted with a dot while on
        g.setColour (on ? col::accentSoft : col::panelLight.brighter (over ? 0.06f : 0.0f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        drawLed (g, { r.getX() + 12.0f, r.getCentreY() }, on, 5.0f);
        return;
    }
    // ordinary button: flat rounded field
    auto c = col::panelLight;
    if (on) c = col::accentSoft;
    if (over && b.isEnabled()) c = c.brighter (0.06f);
    if (down) c = c.darker (0.15f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 8.0f);
    if (props["led"])
        drawLed (g, { r.getX() + 12.0f, r.getCentreY() }, on, 5.0f);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const auto& props = b.getProperties();
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat();
    if (props.contains ("icon"))
    {
        auto icon = props["icon"].toString();
        drawIcon (g, icon, r, ! b.isEnabled() ? col::textFaint : (on ? col::accent : (over ? col::text : col::textDim)));
        return;
    }
    const bool lit = on || over;
    juce::Colour c = ! b.isEnabled() ? col::textFaint : (on ? col::accent : (lit ? col::text : col::textDim));
    if (props["vtab"])
    {
        g.setFont (on ? fontMedium (12.5f) : font (12.5f));
        g.setColour (on ? col::accent : (over ? col::text : col::textDim));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (18.0f), juce::Justification::centredLeft);
        return;
    }
    if (props["pill"])
    {
        g.setFont (font (10.5f, true));
        g.setColour (on ? col::accent : col::textDim);
        g.drawText (b.getButtonText(), r.withTrimmedLeft (20.0f).withTrimmedRight (6.0f), juce::Justification::centred);
        return;
    }
    if (props["led"]) r.removeFromLeft (16.0f);
    g.setFont (props["seg"] ? fontMedium (11.5f) : getTextButtonFont (b, b.getHeight()));
    g.setColour (c);
    g.drawFittedText (b.getButtonText(), r.toNearestInt().reduced (4, 0), juce::Justification::centred, 1);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    const auto& props = box.getProperties();
    const bool over = box.isMouseOver (true);
    if (props["plain"])
        return; // preset name: just the text
    const bool chip = props["chip"];
    g.setColour ((chip ? col::chip : col::panelLight).brighter (over ? 0.05f : 0.0f));
    g.fillRoundedRectangle (r, chip ? r.getHeight() * 0.5f : 8.0f);
    if (! chip && box.hasKeyboardFocus (true))
    {
        g.setColour (col::accent);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    }
    juce::Path p;
    const float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
    p.startNewSubPath (cx - 4.0f, cy - 2.0f);
    p.lineTo (cx, cy + 2.0f);
    p.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (col::textDim);
    g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    if (box.getProperties()["plain"]) return fontMedium (15.0f);
    if (box.getProperties()["chip"]) return fontMedium (12.0f);
    return font (12.5f);
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    const auto& props = box.getProperties();
    if (props["plain"])
        label.setBounds (0, 0, box.getWidth(), box.getHeight());
    else
        label.setBounds (8, 0, box.getWidth() - 28, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (props["plain"] || props["chip"] ? juce::Justification::centredLeft : juce::Justification::centred);
    label.setBorderSize ({ 0, props["plain"] ? 0 : 4, 0, 0 });
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (col::panelLight);
    g.setColour (col::panelEdge);
    g.drawRect (0, 0, w, h, 1);
}

void LookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                     bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                     const juce::String& shortcutKeyText, const juce::Drawable*, const juce::Colour* textColour)
{
    auto r = area.toFloat();
    if (isSeparator)
    {
        g.setColour (col::panelEdge);
        g.fillRect (r.reduced (12.0f, 0.0f).withSizeKeepingCentre (r.getWidth() - 24.0f, 1.0f));
        return;
    }
    if (isHighlighted && isActive)
    {
        g.setColour (col::accentSoft);
        g.fillRoundedRectangle (r.reduced (4.0f, 1.0f), 6.0f);
    }
    // the chosen item: a small, thin tick in green and the name in green
    if (isTicked)
    {
        const float cy = r.getCentreY(), x0 = r.getX() + 13.0f;
        juce::Path tick;
        tick.startNewSubPath (x0, cy + 0.2f);
        tick.lineTo (x0 + 2.8f, cy + 2.9f);
        tick.lineTo (x0 + 8.0f, cy - 3.0f);
        g.setColour (col::accent);
        g.strokePath (tick, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    auto c = textColour != nullptr ? *textColour : col::text;
    if (! isActive) c = col::textFaint;
    else if (isTicked) c = col::accent;
    else if (isHighlighted) c = col::accent2;
    g.setColour (c);
    g.setFont (isTicked ? fontMedium (13.5f) : font (13.5f));
    auto tr = r.withTrimmedLeft (28.0f).withTrimmedRight (hasSubMenu ? 24.0f : 12.0f);
    g.drawFittedText (text, tr.toNearestInt(), juce::Justification::centredLeft, 1);
    if (shortcutKeyText.isNotEmpty())
    {
        g.setColour (col::textFaint);
        g.setFont (font (12.0f));
        g.drawText (shortcutKeyText, tr, juce::Justification::centredRight);
    }
    if (hasSubMenu)
    {
        juce::Path arrow;
        const float x = r.getRight() - 14.0f, cy = r.getCentreY();
        arrow.startNewSubPath (x - 2.0f, cy - 4.0f);
        arrow.lineTo (x + 2.0f, cy);
        arrow.lineTo (x - 2.0f, cy + 4.0f);
        g.setColour (col::textDim);
        g.strokePath (arrow, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void LookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
{
    g.setFont (capsFont (8.5f));
    g.setColour (col::textDim);
    g.drawFittedText (name.toUpperCase(), area.withTrimmedLeft (28).withTrimmedBottom (2), juce::Justification::bottomLeft, 1);
}

void LookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int, int& idealWidth, int& idealHeight)
{
    if (isSeparator)
    {
        idealWidth = 50;
        idealHeight = 9;
        return;
    }
    idealHeight = 26;
    idealWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (fontMedium (13.5f), text)) + 28 + 28;
}

void LookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    g.setColour (col::chip);
    g.fillRoundedRectangle (r, 8.0f);
    juce::AttributedString s;
    s.setJustification (juce::Justification::centredLeft);
    s.append (text, font (13.0f), col::text);
    juce::TextLayout tl;
    tl.createLayout (s, (float) w - 20.0f);
    tl.draw (g, r.reduced (10.0f, 8.0f));
}

juce::Rectangle<int> LookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea)
{
    juce::AttributedString s;
    s.append (tipText, font (13.0f));
    juce::TextLayout tl;
    tl.createLayout (s, 260.0f);
    const int w = (int) tl.getWidth() + 22, h = (int) tl.getHeight() + 18;
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 16,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 8) : screenPos.y + 16, w, h)
        .constrainedWithin (parentArea);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft (r.getHeight()).reduced (5.0f);
    g.setColour (b.getToggleState() ? col::accent : col::chip.brighter (over ? 0.08f : 0.0f));
    g.fillRoundedRectangle (box, 5.0f);
    if (b.getToggleState())
    {
        juce::Path tick;
        tick.startNewSubPath (box.getX() + box.getWidth() * 0.26f, box.getCentreY());
        tick.lineTo (box.getX() + box.getWidth() * 0.44f, box.getBottom() - box.getHeight() * 0.28f);
        tick.lineTo (box.getRight() - box.getWidth() * 0.24f, box.getY() + box.getHeight() * 0.3f);
        g.setColour (col::background);
        g.strokePath (tick, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (col::text);
    g.setFont (font (13.0f));
    g.drawFittedText (b.getButtonText(), r.toNearestInt().withTrimmedLeft (4), juce::Justification::centredLeft, 2);
}

void LookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize,
                                 bool over, bool down)
{
    // thin rounded thumb, no track
    auto r = vertical ? juce::Rectangle<float> ((float) x + (float) w * 0.5f - 2.0f, (float) thumbStart + 2.0f, 4.0f, (float) thumbSize - 4.0f)
                      : juce::Rectangle<float> ((float) thumbStart + 2.0f, (float) y + (float) h * 0.5f - 2.0f, (float) thumbSize - 4.0f, 4.0f);
    g.setColour (col::textDim.withAlpha (down ? 0.7f : (over ? 0.5f : 0.3f)));
    g.fillRoundedRectangle (r, 2.0f);
}

void LookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging)
{
    // three small dots in the corner
    g.setColour (col::textDim.withAlpha (dragging ? 0.8f : (over ? 0.55f : 0.3f)));
    const float s = 2.0f, x0 = (float) w - 5.0f, y0 = (float) h - 5.0f;
    for (auto [dx, dy] : { std::pair<float, float> { 0, 0 }, { -5, 0 }, { 0, -5 }, { -10, 0 }, { -5, -5 }, { 0, -10 } })
        g.fillEllipse (x0 + dx - s * 0.5f, y0 + dy - s * 0.5f, s, s);
}

void LookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    if (e.getProperties()["plain"])
        return; // the search field sits inside the preset pill
    g.setColour (e.hasKeyboardFocus (true) ? col::accent : col::panelEdge);
    g.drawRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f), 8.0f, 1.0f);
}

} // namespace ui
