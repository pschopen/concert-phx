// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{

// Concert-PHX "cards" look: near-black background, soft rounded cards, green accent
namespace col
{
const juce::Colour bgTop { 0xff1a1d21 };      // (unused faceplate gradient)
const juce::Colour bgBottom { 0xff121417 };
const juce::Colour background { 0xff0f1114 }; // behind the cards
const juce::Colour panel { 0xff171a1e };      // card
const juce::Colour panelLo { 0xff13161a };
const juce::Colour panelHi { 0xff262b31 };    // raised buttons (top of their gradient)
const juce::Colour buttonLo { 0xff1e2227 };   // raised buttons (bottom)
const juce::Colour panelLight { 0xff1e2227 }; // pill / field inside a card
const juce::Colour chip { 0xff272c32 };       // chip inside a pill (keyword)
const juce::Colour panelEdge { 0xff24282e };  // separators, outlines of input fields
const juce::Colour glass { 0xff121418 };      // displays (EQ, envelope, lists)
const juce::Colour text { 0xffe8eaed };
const juce::Colour textDim { 0xff80868f };
const juce::Colour textFaint { 0xff545a62 };
const juce::Colour accent { 0xff4fd88f };     // green
const juce::Colour accent2 { 0xff8cf0bb };    // brighter: highlights, value text while dragging
const juce::Colour accentDeep { 0xff1d6a44 }; // dark green: start of gradients
const juce::Colour accentSoft { 0xff1b2a22 }; // green-tinted fill of chosen tabs and pills
const juce::Colour lcd { 0xff8cf0bb };        // text in displays
const juce::Colour lcdOff { 0xff0a2a1a };     // grid lines in displays
const juce::Colour capHi { 0xff262a30 };      // knob disc (top of its gradient)
const juce::Colour capLo { 0xff1c1f24 };
const juce::Colour track { 0xff262a30 };      // knob ring, meter background
const juce::Colour ledOff { 0xff16291f };
const juce::Colour cool { 0xff6fe0a8 };
const juce::Colour danger { 0xffffb347 };     // clipping
} // namespace col

// Typeface in four weights: Helvetica Neue on macOS, Segoe UI on Windows, the system sans elsewhere
// (where a weight is missing the font falls back to regular)
#if JUCE_MAC
inline const char* kTypeface = "Helvetica Neue";
inline const char* kStyleMedium = "Medium";
inline const char* kStyleLight = "Light";
#elif JUCE_WINDOWS
inline const char* kTypeface = "Segoe UI";
inline const char* kStyleMedium = "Semibold";
inline const char* kStyleLight = "Light";
#else
inline const char* kTypeface = "<Sans-Serif>";
inline const char* kStyleMedium = "Medium";
inline const char* kStyleLight = "Light";
#endif

inline juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (kTypeface, h, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font fontMedium (float h) { return juce::Font (juce::FontOptions (kTypeface, kStyleMedium, h)); }
inline juce::Font fontLight (float h) { return juce::Font (juce::FontOptions (kTypeface, kStyleLight, h)); }

// spaced capitals for captions
inline juce::Font capsFont (float h)
{
    return juce::Font (juce::FontOptions (kTypeface, h, juce::Font::bold)).withExtraKerningFactor (0.14f);
}

// raised: a card with a soft drop shadow; otherwise a display field (glass)
void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 14.0f, bool raised = true);
void drawGear (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c);
void drawLed (juce::Graphics& g, juce::Point<float> centre, bool on, float size = 5.0f);
void drawFaceplate (juce::Graphics& g, juce::Rectangle<float> face); // brushed metal strip (top bar)
void drawScrew (juce::Graphics& g, juce::Point<float> centre, float radius);

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (11.5f); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>& area, const juce::String& sectionName) override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight, int& idealWidth,
                                    int& idealHeight) override;
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize,
                        bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 10; }
    void drawCornerResizer (juce::Graphics&, int w, int h, bool over, bool dragging) override;
    juce::Font getLabelFont (juce::Label&) override { return font (13.0f); }
};

} // namespace ui
