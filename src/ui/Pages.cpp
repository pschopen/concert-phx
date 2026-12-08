// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "Pages.h"

#include "GlobalPrefs.h"
#include "PluginProcessor.h"

namespace ui
{

void Page::paint (juce::Graphics& g)
{
    g.fillAll (col::background);
    drawPanel (g, getLocalBounds().toFloat().reduced (12.0f), 14.0f, true);
    // title, a dim line under it
    auto head = titleArea();
    g.setColour (col::text);
    g.setFont (font (18.0f));
    g.drawText (title, head.removeFromTop (20), juce::Justification::centredLeft);
    g.setColour (col::textDim);
    g.setFont (font (11.0f));
    g.drawText (subtitle, head, juce::Justification::bottomLeft);
}

void Page::drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& t, const juce::String& hint)
{
    g.setColour (col::textDim);
    g.setFont (capsFont (8.5f));
    g.drawText (t.toUpperCase(), r, juce::Justification::centredLeft);
    if (hint.isNotEmpty())
    {
        g.setColour (col::textDim);
        g.setFont (font (10.5f));
        g.drawText (hint, r, juce::Justification::centredRight);
    }
}

void Page::addClose()
{
    addAndMakeVisible (closeButton);
    closeButton.onClick = [this] { if (onClose) onClose(); };
    closeButton.setTooltip ("Back to the controls (Esc)");
}

// ---------------------------------------------------------------------------
void StorePage::KeywordModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (row < 0 || row >= items.size()) return;
    const bool on = selected.contains (items[row]);
    // tick box as on the preferences page
    // tick box as on the preferences page
    auto box = juce::Rectangle<float> (10.0f, ((float) h - 14.0f) * 0.5f, 14.0f, 14.0f);
    g.setColour (on ? col::accent : col::chip);
    g.fillRoundedRectangle (box, 4.0f);
    if (on)
    {
        juce::Path tick;
        tick.startNewSubPath (box.getX() + 3.5f, box.getCentreY());
        tick.lineTo (box.getX() + 6.0f, box.getBottom() - 4.0f);
        tick.lineTo (box.getRight() - 3.5f, box.getY() + 4.0f);
        g.setColour (col::background);
        g.strokePath (tick, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (on ? col::text : col::textDim);
    g.setFont (font (13.0f));
    g.drawText (items[row], 32, 0, w - 36, h, juce::Justification::centredLeft);
}

void StorePage::KeywordModel::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= items.size()) return;
    if (selected.contains (items[row])) selected.removeString (items[row]);
    else selected.add (items[row]);
    if (changed) changed();
}

StorePage::StorePage (ConcertPHXProcessor& p) : proc (p)
{
    title = "Store";
    subtitle = "Save the current sound as a user preset, give it keywords, import and export presets";
    addClose();
    for (auto* c : { (juce::Component*) &presetList, (juce::Component*) &keywordList, (juce::Component*) &nameEdit,
                      (juce::Component*) &newKeyword, (juce::Component*) &addKeyword, (juce::Component*) &saveButton,
                      (juce::Component*) &deleteButton, (juce::Component*) &exportButton })
        addAndMakeVisible (c);
    presetList.setMultipleSelectionEnabled (true);
    presetList.setRowHeight (22);
    keywordList.setRowHeight (22);
    nameEdit.setFont (fontMedium (13.5f));
    nameEdit.setIndents (8, 6);
    newKeyword.setFont (font (13.0f));
    newKeyword.setIndents (8, 6);
    nameEdit.setTextToShowWhenEmpty ("Preset name", col::textDim);
    newKeyword.setTextToShowWhenEmpty ("New keyword", col::textDim);
    nameEdit.onTextChange = [this] { updateButtons(); };
    kwModel.changed = [this] { keywordList.repaint(); };
    addKeyword.onClick = [this]
    {
        auto k = newKeyword.getText().trim();
        if (k.isEmpty()) return;
        kwModel.items.addIfNotAlreadyThere (k);
        kwModel.selected.addIfNotAlreadyThere (k);
        newKeyword.clear();
        keywordList.updateContent();
        keywordList.repaint();
    };
    newKeyword.onReturnKey = [this] { addKeyword.triggerClick(); };
    saveButton.onClick = [this] { save(); };
    deleteButton.onClick = [this] { remove(); };
    exportButton.onClick = [this] { exportOrImport(); };
    saveButton.setTooltip ("Store the current sound under this name with the ticked keywords");
    deleteButton.setTooltip ("Remove the selected user presets (cannot be undone)");
    exportButton.setTooltip ("Export the selected user presets to a folder, or import preset files when none is selected. "
                              "User presets saved in PhoenixVerb can be imported too; they get the keyword PhoenixVerb");
}

void StorePage::refresh()
{
    auto& lib = PresetLibrary::get();
    userNames.clear();
    for (auto& u : lib.user())
        userNames.add (u.name);
    kwModel.items = lib.allKeywordsForStore();
    kwModel.selected.clear();
    if (auto* cur = lib.find (proc.currentPreset))
        kwModel.selected = cur->keywords;
    nameEdit.setText (proc.currentPreset, false);
    presetList.updateContent();
    presetList.deselectAllRows();
    keywordList.updateContent();
    repaint();
    updateButtons();
}

int StorePage::getNumRows() { return userNames.size(); }

void StorePage::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= userNames.size()) return;
    if (selected)
    {
        g.setColour (col::accentSoft);
        g.fillRoundedRectangle (0.0f, 1.0f, (float) w, (float) h - 2.0f, 8.0f);
    }
    g.setColour (selected ? col::accent : col::text);
    g.setFont (selected ? fontMedium (13.0f) : font (13.0f));
    g.drawText (userNames[row], 10, 0, w - 12, h, juce::Justification::centredLeft);
}

void StorePage::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < userNames.size() && presetList.getNumSelectedRows() == 1)
        nameEdit.setText (userNames[row], false);
    updateButtons();
}

void StorePage::updateButtons()
{
    const auto name = nameEdit.getText().trim();
    saveButton.setButtonText (userNames.contains (name) ? "Replace" : "Save New");
    saveButton.setEnabled (name.isNotEmpty());
    const bool sel = presetList.getNumSelectedRows() > 0;
    deleteButton.setEnabled (sel);
    exportButton.setButtonText (sel ? "Export" : "Import");
}

void StorePage::save()
{
    const auto name = nameEdit.getText().trim();
    if (name.isEmpty()) return;
    auto values = proc.currentValues();
    const auto eq = proc.currentEq();
    auto& lib = PresetLibrary::get();
    lib.saveUser (name, kwModel.selected, values, eq, true);
    if (auto* p = lib.find (name, true))
    {
        proc.currentPreset = p->name;
        proc.currentKeyword = PresetLibrary::kUser;
        proc.presetValues = values;
        proc.presetEq = eq;
    }
    refresh();
    if (onLibraryChanged) onLibraryChanged();
}

void StorePage::remove()
{
    juce::StringArray names;
    for (int i = 0; i < presetList.getNumSelectedRows(); ++i)
        names.add (userNames[presetList.getSelectedRow (i)]);
    auto opts = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                    .withTitle ("Delete presets")
                    .withMessage ("Delete " + juce::String (names.size()) + " user preset(s)? There is no undo.")
                    .withButton ("Delete").withButton ("Cancel").withAssociatedComponent (this);
    juce::AlertWindow::showAsync (opts, [this, names] (int r)
                                  {
                                      if (r != 1) return;
                                      PresetLibrary::get().deleteUser (names);
                                      refresh();
                                      if (onLibraryChanged) onLibraryChanged();
                                  });
}

void StorePage::exportOrImport()
{
    const bool exporting = presetList.getNumSelectedRows() > 0;
    juce::StringArray names;
    for (int i = 0; i < presetList.getNumSelectedRows(); ++i)
        names.add (userNames[presetList.getSelectedRow (i)]);
    auto opts = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                    .withTitle (exporting ? "Export presets" : "Import presets")
                    .withMessage ("If presets with the same name already exist, should they be replaced?")
                    .withButton ("Replace").withButton ("Keep existing").withButton ("Cancel").withAssociatedComponent (this);
    juce::AlertWindow::showAsync (opts, [this, exporting, names] (int r)
    {
        if (r == 0) return;
        const bool replace = r == 1;
        if (exporting)
        {
            chooser = std::make_unique<juce::FileChooser> ("Export to folder", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                  [names, replace] (const juce::FileChooser& fc)
                                  {
                                      if (fc.getResult().isDirectory())
                                          PresetLibrary::get().exportUser (names, fc.getResult(), replace);
                                  });
        }
        else
        {
            // start in PhoenixVerb's user preset folder when it exists: its presets are converted on import
            const auto pv = PresetLibrary::phoenixUserFolder();
            const auto start = pv.isDirectory() && pv.getNumberOfChildFiles (juce::File::findFiles, "*.xml") > 0
                                   ? pv : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
            chooser = std::make_unique<juce::FileChooser> ("Import presets (Concert-PHX or PhoenixVerb user presets)", start, "*.xml");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                                  [this, replace] (const juce::FileChooser& fc)
                                  {
                                      PresetLibrary::get().importFiles (fc.getResults(), replace);
                                      refresh();
                                      if (onLibraryChanged) onLibraryChanged();
                                  });
        }
    });
}

void StorePage::paint (juce::Graphics& g)
{
    Page::paint (g);
    // rounded dark fields behind the two lists
    g.setColour (col::glass);
    for (auto* l : { &keywordList, &presetList })
        g.fillRoundedRectangle (l->getBounds().toFloat().expanded (6.0f), 10.0f);
    drawSectionTitle (g, nameEdit.getBounds().withRight (saveButton.getRight()).translated (0, -20).withHeight (14), "New preset");
    drawSectionTitle (g, keywordList.getBounds().expanded (6, 0).translated (0, -26).withHeight (14), "Keywords", "click to tick");
    drawSectionTitle (g, presetList.getBounds().expanded (6, 0).translated (0, -26).withHeight (14), "User presets", "shift / cmd-click for several");
    if (userNames.isEmpty())
    {
        g.setColour (col::textFaint);
        g.setFont (font (12.5f));
        g.drawFittedText ("No user presets yet.\nSave the current sound with Save New, or import presets.", presetList.getBounds().reduced (20),
                          juce::Justification::centred, 3);
    }
}

void StorePage::resized()
{
    // two columns: the new preset (name, keywords) on the left, the user presets on the right;
    // both bottom rows of buttons on one line
    static constexpr int rowH = 28, gap = 8, bw = 96, titleH = 20;
    closeButton.setBounds (titleArea().removeFromRight (84).withSizeKeepingCentre (84, 30));
    auto r = contentArea();
    auto bottom = r.removeFromBottom (rowH);
    r.removeFromBottom (gap);
    const int colW = (r.getWidth() - 24) / 2;
    auto left = r.removeFromLeft (colW);
    r.removeFromLeft (24);
    auto right = r;
    auto bottomL = bottom.removeFromLeft (colW);
    bottom.removeFromLeft (24);
    auto bottomR = bottom;

    left.removeFromTop (titleH);
    auto nameRow = left.removeFromTop (rowH);
    saveButton.setBounds (nameRow.removeFromRight (bw));
    nameRow.removeFromRight (gap);
    nameEdit.setBounds (nameRow);
    left.removeFromTop (14 + titleH);
    keywordList.setBounds (left.reduced (6));
    addKeyword.setBounds (bottomL.removeFromRight (bw));
    bottomL.removeFromRight (gap);
    newKeyword.setBounds (bottomL);

    right.removeFromTop (titleH);
    presetList.setBounds (right.reduced (6));
    exportButton.setBounds (bottomR.removeFromRight (bw));
    bottomR.removeFromRight (gap);
    deleteButton.setBounds (bottomR.removeFromRight (bw));
}

// ---------------------------------------------------------------------------
PrefPage::PrefPage()
{
    title = "Preferences";
    subtitle = "These settings apply to every instance of Concert-PHX";
    addClose();
    struct Item { const char* text; const char* key; bool inv; };
    const Item items[] = {
        { "Clear reverb tails when the host relocates (rollback / jump)", "clearTails", false },
        { "Load the first preset when the keyword changes", "loadOnKeyword", false },
        { "Display preset names when parameters are automated", "displayPreset", false },
        { "Restore missing user presets from sessions", "restoreMissing", false },
        { "Equal-power Mix (off: linear crossfade)", "evenPowerMix", false },
        { "Show tooltips", "tooltips", false },
    };
    auto& prefs = GlobalPrefs::get();
    const bool vals[] = { prefs.clearTailsOnRelocate(), prefs.loadOnKeyword(), prefs.displayPresetFromAutomation(),
                          prefs.restoreMissingPresets(), prefs.evenPowerMix(), prefs.tooltips() };
    int i = 0;
    for (auto& it : items)
    {
        auto* t = toggles.add (new juce::ToggleButton (it.text));
        t->setToggleState (vals[i++], juce::dontSendNotification);
        const juce::String key = it.key;
        t->onClick = [t, key] { GlobalPrefs::get().set (key, t->getToggleState()); };
        addAndMakeVisible (t);
    }
    const float sizes[3] = { 1.0f, 1.5f, 2.0f };
    const char* names[3] = { "100 %", "150 %", "200 %" };
    for (int i = 0; i < 3; ++i)
    {
        sizeButtons[i].setButtonText (names[i]);
        sizeButtons[i].onClick = [this, v = sizes[i]] { if (onScale) onScale (v); };
        addAndMakeVisible (sizeButtons[i]);
    }
}

void PrefPage::resized()
{
    closeButton.setBounds (titleArea().removeFromRight (84).withSizeKeepingCentre (84, 30));
    auto r = contentArea();
    for (auto* t : toggles)
    {
        t->setBounds (r.removeFromTop (28));
        r.removeFromTop (6);
    }
    r.removeFromTop (14 + 20);
    auto row = r.removeFromTop (30);
    for (auto& b : sizeButtons)
    {
        b.setBounds (row.removeFromLeft (72));
        row.removeFromLeft (8);
    }
}

void PrefPage::paint (juce::Graphics& g)
{
    Page::paint (g);
    drawSectionTitle (g, sizeButtons[0].getBounds().withWidth (240).translated (0, -20).withHeight (14), "Window size",
                      "");
    g.setColour (col::textFaint);
    g.setFont (font (10.5f));
    g.drawText ("this instance - or drag the lower right corner", sizeButtons[2].getBounds().translated (88, 0).withWidth (300),
                juce::Justification::centredLeft);
}

void PrefPage::showScale (float s)
{
    const float sizes[3] = { 1.0f, 1.5f, 2.0f };
    for (int i = 0; i < 3; ++i)
        sizeButtons[i].setToggleState (std::abs (s - sizes[i]) < 0.02f, juce::dontSendNotification);
}

// ---------------------------------------------------------------------------
InfoPage::InfoPage (const juce::String& wrapperType) : format (wrapperType)
{
    title = "About Concert-PHX";
    subtitle = "Open source algorithmic reverb";
    addClose();
    addAndMakeVisible (openFolder);
    openFolder.onClick = [] { PresetLibrary::appFolder().startAsProcess(); };
}

void InfoPage::paint (juce::Graphics& g)
{
    Page::paint (g);
    auto r = contentArea().withTrimmedBottom (28 + 12);
    g.setColour (col::text);
    g.setFont (font (13.5f));
    juce::String txt;
    txt << "Concert-PHX  " << CONCERTPHX_VERSION << "\n"
        << "Format: " << format << "\n"
        << "Build: " << __DATE__ << "\n\n"
        << "Stereo / mono-to-stereo / mono reverb with a diffused early-reflection engine,\n"
        << "envelope-shaped injection and a ten-segment recirculating tank.\n\n"
        << "Free software under the GPLv3 (binaries: AGPLv3, built with JUCE).\n"
        << "Source code: github.com/pschopen/concert-phx\n\n"
        << "Factory presets: " << (int) PresetLibrary::get().factory().size()
        << "    User presets: " << (int) PresetLibrary::get().user().size() << "\n"
        << "User data: " << PresetLibrary::appFolder().getFullPathName();
    g.drawFittedText (txt, r, juce::Justification::topLeft, 12);
}

void InfoPage::resized()
{
    closeButton.setBounds (titleArea().removeFromRight (84).withSizeKeepingCentre (84, 30));
    openFolder.setBounds (contentArea().removeFromBottom (30).removeFromLeft (180));
}

} // namespace ui
