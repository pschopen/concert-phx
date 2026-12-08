// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once

#include "PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/Displays.h"
#include "ui/Pages.h"
#include "ui/Theme.h"

class ConcertPHXEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit ConcertPHXEditor (ConcertPHXProcessor&);
    ~ConcertPHXEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int kBaseW = 780, kBaseH = 480;
    static constexpr float kMinScale = 0.75f, kMaxScale = 3.0f;

private:
    // all content lives in a 780 x 480 component that is scaled to the window size
    class Content : public juce::Component
    {
    public:
        explicit Content (ConcertPHXEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        ConcertPHXEditor& ed;
    };

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void layout();
    void showSubpage (int i);
    void refreshKeywordBox();
    void refreshPresetBox();
    void selectKeyword (int index, bool allowLoad);
    void selectPreset (int index);
    void stepPreset (int delta);
    void stepGroup (int delta);
    void stepKeyword (int delta);
    void runSearch();
    void flash (const juce::String& msg);
    void setScale (float s);
    void showPage (ui::Page* p);
    void updateTooltips();
    void updateEditState();
    void updateHeardDecay();
    juce::RangedAudioParameter& P (int id) { return *proc.apvts.getParameter (fx::paramInfo (id).id); }

    ConcertPHXProcessor& proc;
    ui::LookAndFeel lnf;
    Content content { *this };
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    // header card
    juce::TextButton prefButton { "Pref" }, favoriteButton { "Favorite" }, prevButton { "<" }, nextButton { ">" };
    ui::SearchButton searchButton;
    juce::ComboBox keywordBox, presetBox;
    juce::TextEditor searchField;
    juce::String flashText;
    int flashCountdown = 0;

    juce::TextButton storeButton { "Store" }, reloadButton { "Reload" }, compareButton { "Compare" };

    // main card
    std::unique_ptr<ui::LevelMeters> levelMeters;
    std::unique_ptr<ui::Knob> predelay, reverbTime, reverbSize, earlyLevel, reverbLevel, mix;
    // pages (Attack, Tail, Early, EQ)
    std::unique_ptr<ui::StepSwitch> reverbType;
    std::unique_ptr<ui::Knob> width;
    std::unique_ptr<ui::Knob> diffSize, diffusion, envAttack, envTime, envSlope;
    std::unique_ptr<ui::Knob> xover, lowMid, dampFreq, dampFactor;
    std::unique_ptr<ui::Knob> earlyAttack, earlyTime, earlySlope;
    std::unique_ptr<ui::Knob> earlyPredelay, earlyPageLevel; // the main card's Predelay and Early, repeated on the Early page
    std::unique_ptr<ui::TapDisplay> envDisplay, erDisplay;
    std::unique_ptr<ui::DecayBalanceDisplay> balanceDisplay;
    std::unique_ptr<ui::MeterArea> meters; // the EQ display
    std::unique_ptr<ui::Knob> outFreq;
    std::unique_ptr<ui::FilterTypeButtons> filterButtons;
    static constexpr int kNumPages = 4;
    std::vector<juce::Component*> pageComponents[kNumPages];
    juce::TextButton pageButtons[kNumPages];

    // overlays
    std::unique_ptr<ui::StorePage> storePage;
    std::unique_ptr<ui::PrefPage> prefPage;
    std::unique_ptr<ui::InfoPage> infoPage;
    ui::Page* activePage = nullptr;

    juce::StringArray keywords;
    std::vector<const PresetLibrary::Preset*> presetsInKeyword;
    std::array<float, fx::kNumDspParams> lastValues {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConcertPHXEditor)
};
