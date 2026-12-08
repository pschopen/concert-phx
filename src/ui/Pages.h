// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once

#include "Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

class ConcertPHXProcessor;

namespace ui
{

class Page : public juce::Component
{
public:
    std::function<void()> onClose;
    void paint (juce::Graphics&) override;
protected:
    juce::String title, subtitle;
    juce::TextButton closeButton { "Back" };
    void addClose();
    // a card 12 px from the edge, content 24 px inside it, under the title
    juce::Rectangle<int> titleArea() const { return getLocalBounds().reduced (12).reduced (24, 20).removeFromTop (36); }
    juce::Rectangle<int> contentArea() const { return getLocalBounds().reduced (12).reduced (24, 20).withTrimmedTop (54); }
    static void drawSectionTitle (juce::Graphics&, juce::Rectangle<int> r, const juce::String& title, const juce::String& hint = {});
};

// user preset management (the "Store" page)
class StorePage : public Page, private juce::ListBoxModel
{
public:
    explicit StorePage (ConcertPHXProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
    std::function<void()> onLibraryChanged;

private:
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void selectedRowsChanged (int) override { updateButtons(); }
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;

    void updateButtons();
    void save();
    void remove();
    void exportOrImport();

    class KeywordModel : public juce::ListBoxModel
    {
    public:
        juce::StringArray items, selected;
        std::function<void()> changed;
        int getNumRows() override { return items.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool) override;
        void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    };

    ConcertPHXProcessor& proc;
    juce::ListBox presetList { "user", this };
    KeywordModel kwModel;
    juce::ListBox keywordList { "keywords", &kwModel };
    juce::TextEditor nameEdit, newKeyword;
    juce::TextButton addKeyword { "Add" }, saveButton { "Save New" }, deleteButton { "Delete" }, exportButton { "Import" };
    juce::StringArray userNames;
    std::unique_ptr<juce::FileChooser> chooser;
};

class PrefPage : public Page
{
public:
    PrefPage();
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void (float)> onScale; // window size of this instance
    void showScale (float s);

private:
    juce::TextButton sizeButtons[3];
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::StringArray keys;
    juce::Array<bool> invert;
};

class InfoPage : public Page
{
public:
    explicit InfoPage (const juce::String& wrapperType);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String format;
    juce::TextButton openFolder { "Open preset folder" };
};

} // namespace ui
