// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "PluginEditor.h"
#include "GlobalPrefs.h"

using namespace ui;

namespace
{
// Layout (780 x 480), "cards": three rounded cards 12 px from the edge, 12 px apart.
// Header card 12..64, main card 76..262, page card 274..468 (vertical tabs on its left).
const juce::Rectangle<int> kHeaderCard { 12, 12, 756, 52 }, kMainCard { 12, 76, 756, 186 }, kPageCard { 12, 274, 756, 194 };
const juce::Rectangle<int> kLogoArea { 26, 20, 124, 36 };
const juce::Rectangle<int> kPresetPill { 196, 20, 344, 36 }, kActionPill { 556, 22, 164, 32 };
const juce::Rectangle<int> kPageArea { 140, 286, 616, 170 }; // right of the tabs

const char* tipText (int id)
{
    switch (id)
    {
        case fx::kMix: return "Balance between the unprocessed input and the reverb. Use Wet (100 %) when Concert-PHX runs on an aux or send. Loading a preset leaves Mix unchanged.";
        case fx::kPredelay: return "Time before anything of the reverb is heard. A short gap keeps the dry source clear and in front.";
        case fx::kReverbTime: return "How long the tail lasts. The same setting decays longer in a bigger room and shorter in a small one; "
                                     "the green value below (\u2248) is the decay you actually hear with the current Size and Reverb Type.";
        case fx::kEarlyLevel: return "Volume of the early reflections - the first echoes from nearby walls that tell the ear how far away the source is.";
        case fx::kReverbLevel: return "Volume of the late reverb tail.";
        case fx::kOutFreq: return "Corner frequency of the EQ's cut filter (the square point in the display); its type is set with the buttons below. Bypassed while the EQ is switched off.";
        case fx::kReverbType: return "Algorithm of the tail. Plate: densest build-up. Chamber: dense and neutral. Hall: more open, with audible late echoes.";
        case fx::kDiffuserSize: return "Grain of the diffusion. 'Linked' scales it with the room size, which suits most settings.";
        case fx::kDiffusion: return "How strongly the input is smeared before it enters the tail. More diffusion softens sharp attacks such as drums.";
        case fx::kEnvAttack: return "Shape of the build-up: low values put the energy at the start, high values let the reverb swell in later.";
        case fx::kEnvTime: return "Length of the build-up phase during which the signal is fed into the tail.";
        case fx::kEnvSlope: return "Dulls the later part of the build-up. Lower settings make the later (darker) bars darker in sound.";
        case fx::kReverbSize: return "Dimensions of the virtual space in metres. Bigger rooms spread the echoes further apart.";
        case fx::kXoverFreq: return "Frequency that separates the low and the mid band for the Low-Mid control.";
        case fx::kLowMidBalance: return "Decay balance between lows and mids: below the centre the bass rings longer, above it the mids do.";
        case fx::kDampFreq: return "Above this frequency the tail loses treble over time, as air absorbs high frequencies.";
        case fx::kDampFactor: return "How fast the treble above Damp Freq fades: at 0 (dark) it fades quickly, at 10 (bright) it lasts.";
        case fx::kWidth: return "Stereo width of the reverb. Very wide settings can lose level when the mix is summed to mono.";
        case fx::kEarlyAttack: return "Shape of the early reflections: low values emphasise the first echoes, high values the later ones.";
        case fx::kEarlyTime: return "Time span of the early reflections. Longer spans suggest a larger stage around the source.";
        case fx::kEarlySlope: return "Dulls the later early reflections. Lower settings make them darker in sound (darker bars).";
        default: return "";
    }
}
juce::String tip (int id) { return juce::String (juce::CharPointer_UTF8 (tipText (id))); }
} // namespace

// ---------------------------------------------------------------------------
void ConcertPHXEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (col::background);
    for (auto r : { kHeaderCard, kMainCard, kPageCard })
        drawPanel (g, r.toFloat(), 14.0f, true);

    // logo: Concert in light text, -PHX bold in green
    {
        auto lr = kLogoArea.toFloat();
        juce::GlyphArrangement a;
        a.addLineOfText (fontLight (18.0f).withExtraKerningFactor (0.01f), "Concert", lr.getX() + 6.0f, lr.getCentreY() + 6.0f);
        g.setColour (col::text);
        a.draw (g);
        juce::Path ap;
        a.createPath (ap);
        juce::GlyphArrangement b;
        b.addLineOfText (font (18.0f, true).withExtraKerningFactor (0.01f), "-PHX", ap.getBounds().getRight() + 1.5f, lr.getCentreY() + 6.0f);
        g.setColour (col::accent);
        b.draw (g);
    }

    // preset pill and the pill behind Store / Reload / Compare
    g.setColour (col::panelLight);
    g.fillRoundedRectangle (kPresetPill.toFloat(), 18.0f);
    g.fillRoundedRectangle (kActionPill.toFloat(), 16.0f);
    g.setColour (col::panelEdge.brighter (0.15f));
    for (auto* b : { (juce::Component*) &ed.reloadButton, (juce::Component*) &ed.compareButton })
        g.fillRect ((float) b->getX(), (float) kActionPill.getY() + 9.0f, 1.0f, (float) kActionPill.getHeight() - 18.0f);

    // main card: line between the room controls and the levels
    g.setColour (col::panelEdge);
    g.fillRect (380.0f, 114.0f, 1.0f, 94.0f);

    // under the tabs: a short message now and then (search results and the like)
    if (ed.flashCountdown > 0)
    {
        g.setColour (col::accent);
        g.setFont (fontMedium (10.5f));
        g.drawFittedText (ed.flashText, juce::Rectangle<int> (28, 440, 104, 14), juce::Justification::centredLeft, 1);
    }
}

void ConcertPHXEditor::Content::mouseDown (const juce::MouseEvent& e)
{
    if (kLogoArea.contains (e.getPosition()))
        ed.showPage (ed.infoPage.get());
    ed.grabKeyboardFocus();
}

// ---------------------------------------------------------------------------
ConcertPHXEditor::ConcertPHXEditor (ConcertPHXProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
    addAndMakeVisible (content);
    setWantsKeyboardFocus (true);

    auto add = [this] (juce::Component& c) { content.addAndMakeVisible (c); };

    // ---- header card
    for (auto* b : { &favoriteButton, &prevButton, &nextButton })
        add (*b);
    add (searchButton);
    add (keywordBox);
    add (presetBox);
    content.addChildComponent (searchField);
    prefButton.setTooltip ("Settings for every instance of Concert-PHX: tooltips, window size and more");
    favoriteButton.setTooltip ("Add the current preset to the Favorites keyword, or remove it");
    prevButton.setTooltip ("Previous preset (left arrow key)");
    nextButton.setTooltip ("Next preset (right arrow key)");
    searchButton.setTooltip ("Find presets. Plain words: any may match; +word: must match; -word: must not match");
    keywordBox.setTooltip ("Keyword (preset category). The up and down arrow keys switch it");
    presetBox.setTooltip ("Preset. Left and right arrow keys step through the list, Page Up and Page Down jump between groups");
    keywordBox.getProperties().set ("chip", true);
    presetBox.getProperties().set ("plain", true);
    favoriteButton.setClickingTogglesState (false);
    prefButton.getProperties().set ("icon", "gear");
    favoriteButton.getProperties().set ("icon", "star");
    prevButton.getProperties().set ("icon", "left");
    nextButton.getProperties().set ("icon", "right");
    prefButton.onClick = [this] { showPage (prefPage.get()); };
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    favoriteButton.onClick = [this]
    {
        auto& lib = PresetLibrary::get();
        lib.setFavorite (proc.currentPreset, ! lib.isFavorite (proc.currentPreset));
        updateEditState();
        if (keywordBox.getText() == PresetLibrary::kFavorites) refreshPresetBox();
    };
    searchButton.setClickingTogglesState (true);
    searchButton.onClick = [this]
    {
        const bool show = searchButton.getToggleState();
        searchField.setVisible (show);
        for (auto* c : { (juce::Component*) &keywordBox, (juce::Component*) &presetBox, (juce::Component*) &favoriteButton,
                         (juce::Component*) &prevButton, (juce::Component*) &nextButton })
            c->setVisible (! show);
        content.repaint (kPresetPill);
        if (show) { searchField.grabKeyboardFocus(); searchField.selectAll(); }
    };
    searchField.setTextToShowWhenEmpty ("Search presets, e.g. dark +hall -narrow", col::textFaint);
    searchField.setFont (font (13.5f));
    searchField.setIndents (4, 10);
    searchField.getProperties().set ("plain", true);
    searchField.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    searchField.setColour (juce::TextEditor::highlightColourId, col::accentSoft.brighter (0.2f));
    searchField.onReturnKey = [this] { runSearch(); };
    searchField.onEscapeKey = [this] { searchButton.triggerClick(); };
    keywordBox.onChange = [this] { selectKeyword (keywordBox.getSelectedItemIndex(), true); };
    presetBox.onChange = [this] { selectPreset (presetBox.getSelectedItemIndex()); };

    for (auto* b : { &storeButton, &reloadButton, &compareButton })
    {
        add (*b);
        b->getProperties().set ("seg", true);
    }
    add (prefButton); // the gear, on its own at the right
    storeButton.setTooltip ("Save your own presets, assign keywords, import and export them");
    reloadButton.setTooltip ("Discard your changes and load the preset again");
    compareButton.setTooltip ("Switch between the stored preset and your edited version");
    storeButton.onClick = [this] { storePage->refresh(); showPage (storePage.get()); };
    reloadButton.onClick = [this] { proc.reloadPreset(); updateEditState(); };
    compareButton.onClick = [this] { proc.setComparing (! proc.isComparing()); updateEditState(); };

    // ---- main card
    auto knob = [this, &add] (std::unique_ptr<Knob>& k, int id, const juce::String& label)
    {
        k = std::make_unique<Knob> (P (id), id, label);
        k->setTooltip (tip (id));
        add (*k);
    };
    knob (predelay, fx::kPredelay, "Predelay");
    knob (reverbTime, fx::kReverbTime, "Reverb Time");
    knob (reverbSize, fx::kReverbSize, "Size");
    knob (earlyLevel, fx::kEarlyLevel, "Early");
    knob (reverbLevel, fx::kReverbLevel, "Reverb");
    knob (mix, fx::kMix, "Mix");
    levelMeters = std::make_unique<LevelMeters> (proc);
    add (*levelMeters);

    // ---- pages
    reverbType = std::make_unique<StepSwitch> (P (fx::kReverbType), fx::kReverbType, juce::StringArray { "Plate", "Chamber", "Hall" }, "Reverb Type");
    reverbType->setTooltip (tip (fx::kReverbType));
    add (*reverbType);
    knob (diffSize, fx::kDiffuserSize, "Diff Size");
    knob (diffusion, fx::kDiffusion, "Diffusion");
    envDisplay = std::make_unique<TapDisplay> (proc.apvts, TapDisplay::envelope);
    envDisplay->setTooltip ("How the input is fed into the tail over time (approximate)");
    add (*envDisplay);
    knob (envAttack, fx::kEnvAttack, "Attack");
    knob (envTime, fx::kEnvTime, "Time");
    knob (envSlope, fx::kEnvSlope, "Slope");

    knob (width, fx::kWidth, "Width");
    balanceDisplay = std::make_unique<DecayBalanceDisplay> (proc.apvts);
    balanceDisplay->setTooltip ("Where the crossover and the damping act, and which way Low-Mid and Damping tilt the tail "
                                "(a sketch of the settings). The value is the decay you hear in the mids");
    add (*balanceDisplay);
    knob (xover, fx::kXoverFreq, "Xover");
    knob (lowMid, fx::kLowMidBalance, "Low-Mid");
    knob (dampFreq, fx::kDampFreq, "Damp Freq");
    knob (dampFactor, fx::kDampFactor, "Damping");

    erDisplay = std::make_unique<TapDisplay> (proc.apvts, TapDisplay::early);
    erDisplay->setTooltip ("Timing and level of the early reflections (approximate)");
    add (*erDisplay);
    knob (earlyAttack, fx::kEarlyAttack, "Attack");
    knob (earlyTime, fx::kEarlyTime, "Time");
    knob (earlySlope, fx::kEarlySlope, "Slope");
    // the whole early part in one place: when it starts and how loud it is (same parameters as in the main card)
    knob (earlyPredelay, fx::kPredelay, "Predelay");
    knob (earlyPageLevel, fx::kEarlyLevel, "Level");

    meters = std::make_unique<MeterArea> (proc);
    add (*meters);
    knob (outFreq, fx::kOutFreq, "Out Freq");
    filterButtons = std::make_unique<FilterTypeButtons> (P (fx::kFilterType), proc.apvts.getParameter (ConcertPHXProcessor::kEqOnId));
    add (*filterButtons);

    pageComponents[0] = { reverbType.get(), diffSize.get(), diffusion.get(), envDisplay.get(), envAttack.get(), envTime.get(), envSlope.get() };
    pageComponents[1] = { width.get(), balanceDisplay.get(), xover.get(), lowMid.get(), dampFreq.get(), dampFactor.get() };
    pageComponents[2] = { erDisplay.get(), earlyPredelay.get(), earlyAttack.get(), earlyTime.get(), earlySlope.get(), earlyPageLevel.get() };
    pageComponents[3] = { meters.get(), outFreq.get(), filterButtons.get() };
    const char* names[] = { "Attack", "Tail", "Early", "EQ" };
    const char* tips[] = { "Algorithm, diffusion and the build-up of the tail", "Decay balance, damping and width of the tail",
                           "Early reflections: the first echoes that place the source in the room",
                           "EQ of the reverb signal and its cut filter, with a live spectrum" };
    for (int i = 0; i < kNumPages; ++i)
    {
        pageButtons[i].setButtonText (names[i]);
        pageButtons[i].setTooltip (tips[i]);
        pageButtons[i].onClick = [this, i] { showSubpage (i); };
        pageButtons[i].getProperties().set ("vtab", true);
        add (pageButtons[i]);
    }

    // ---- overlays
    storePage = std::make_unique<StorePage> (proc);
    prefPage = std::make_unique<PrefPage>();
    infoPage = std::make_unique<InfoPage> (juce::AudioProcessor::getWrapperTypeDescription (proc.wrapperType));
    for (ui::Page* pg : { (ui::Page*) storePage.get(), (ui::Page*) prefPage.get(), (ui::Page*) infoPage.get() })
    {
        content.addChildComponent (pg);
        pg->onClose = [this] { showPage (nullptr); };
    }
    storePage->onLibraryChanged = [this] { refreshKeywordBox(); };
    prefPage->onScale = [this] (float s) { setScale (s); };

    GlobalPrefs::get().addChangeListener (this);
    updateTooltips();
    refreshKeywordBox();
    showSubpage (proc.subpage);
    layout();
    const float savedScale = proc.uiScale; // setResizeLimits already triggers resized()
    setResizeLimits (juce::roundToInt (kBaseW * kMinScale), juce::roundToInt (kBaseH * kMinScale),
                     juce::roundToInt (kBaseW * kMaxScale), juce::roundToInt (kBaseH * kMaxScale));
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / (double) kBaseH);
    setResizable (true, true); // host resizing plus a corner handle for hosts without it
    setScale (savedScale);
    for (int i = 0; i < fx::kNumDspParams; ++i)
        lastValues[(size_t) i] = proc.apvts.getRawParameterValue (fx::paramInfo (i).id)->load();
    updateEditState();
    updateHeardDecay();
    startTimerHz (15);
}

ConcertPHXEditor::~ConcertPHXEditor()
{
    GlobalPrefs::get().removeChangeListener (this);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void ConcertPHXEditor::setScale (float s)
{
    s = juce::jlimit (kMinScale, kMaxScale, s);
    setSize (juce::roundToInt (kBaseW * s), juce::roundToInt (kBaseH * s));
}

void ConcertPHXEditor::paint (juce::Graphics& g) { g.fillAll (ui::col::background); }

void ConcertPHXEditor::resized()
{
    // the content keeps its 740 x 430 layout and is scaled to fill the window
    const float s = juce::jlimit (kMinScale, kMaxScale,
                                  juce::jmin ((float) getWidth() / (float) kBaseW, (float) getHeight() / (float) kBaseH));
    proc.uiScale = s;
    // centred if a host forces a different aspect ratio
    const float dx = 0.5f * ((float) getWidth() - kBaseW * s), dy = 0.5f * ((float) getHeight() - kBaseH * s);
    content.setTransform (juce::AffineTransform::scale (s).translated (juce::jmax (0.0f, dx), juce::jmax (0.0f, dy)));
    content.setBounds (0, 0, kBaseW, kBaseH);
    if (prefPage != nullptr) prefPage->showScale (s);
}

void ConcertPHXEditor::layout()
{
    // ---- header card: logo | preset pill (keyword chip, name, star, < >) | search | Store Reload Compare | gear
    const auto pp = kPresetPill;
    searchButton.setBounds (pp.getX() + 6, pp.getY() + 4, 28, 28);
    keywordBox.setBounds (pp.getX() + 36, pp.getY() + 5, 102, 26);
    presetBox.setBounds (pp.getX() + 150, pp.getY() + 4, 116, 28);
    favoriteButton.setBounds (pp.getRight() - 76, pp.getY() + 6, 24, 24);
    prevButton.setBounds (pp.getRight() - 52, pp.getY() + 6, 22, 24);
    nextButton.setBounds (pp.getRight() - 30, pp.getY() + 6, 22, 24);
    searchField.setBounds (pp.withTrimmedLeft (36).withTrimmedRight (12));
    const auto ap = kActionPill;
    storeButton.setBounds (ap.getX(), ap.getY(), 48, ap.getHeight());
    reloadButton.setBounds (ap.getX() + 48, ap.getY(), 54, ap.getHeight());
    compareButton.setBounds (ap.getX() + 102, ap.getY(), 62, ap.getHeight());
    prefButton.setBounds (kHeaderCard.getRight() - 12 - 28, kHeaderCard.getCentreY() - 14, 28, 28);

    // ---- main card: knobs with their dial centres on one line, Reverb Time larger; the block from the
    // top of the large ring to the line under it sits in the middle of the card
    static constexpr int cy = 152;
    auto place = [] (Knob& k, int cx, int r, bool sub = false)
    {
        const int dial = 2 * r + 10;
        k.setBounds (cx - (dial + 10) / 2, cy - dial / 2, dial + 10, dial + 18 + (sub ? 15 : 0));
    };
    place (*predelay, 78, 32);
    place (*reverbTime, 196, 46, true);
    place (*reverbSize, 314, 32);
    place (*earlyLevel, 444, 32);
    place (*reverbLevel, 540, 32);
    place (*mix, 636, 32);
    // meters: bars from the top of the knob rings, IN / OUT on the line of the knob names
    levelMeters->setBounds (690, 118, 64, 87);

    // ---- page card: tabs on the left, the page to their right. Every page uses one grid:
    // five equal columns for the knobs (one line at the bottom), above them fields of one height
    // that start and end on the column edges.
    for (int i = 0; i < kNumPages; ++i)
        pageButtons[i].setBounds (24, 286 + i * 40, 104, 32);
    const auto pa = kPageArea;
    static constexpr int gutter = 12, fieldH = 66;
    const float colW = (float) pa.getWidth() / 5.0f;
    auto colX = [&] (int c) { return pa.getX() + juce::roundToInt (colW * (float) c); };       // left edge of column c
    auto colC = [&] (int c) { return pa.getX() + juce::roundToInt (colW * ((float) c + 0.5f)); }; // its centre
    auto field = [&] (juce::Component& comp, int c0, int c1) // columns c0 .. c1
    {
        const int x0 = colX (c0) + (c0 > 0 ? gutter / 2 : 0), x1 = colX (c1 + 1) - (c1 < 4 ? gutter / 2 : 0);
        comp.setBounds (x0, pa.getY(), x1 - x0, fieldH);
    };
    const int rowY = pa.getBottom() - 6 - 88;      // knob row (all pages)
    auto pageKnob = [&] (Knob& k, int c) { k.setBounds (colC (c) - 38, rowY, 76, 88); };
    // Attack: algorithm over the first two columns, the envelope over the other three
    field (*reverbType, 0, 1);
    pageKnob (*diffSize, 0);
    pageKnob (*diffusion, 1);
    field (*envDisplay, 2, 4);
    pageKnob (*envAttack, 2);
    pageKnob (*envTime, 3);
    pageKnob (*envSlope, 4);
    // Tail: the decay balance over the middle three columns, five knobs under it
    field (*balanceDisplay, 1, 3);
    pageKnob (*xover, 0);
    pageKnob (*lowMid, 1);
    pageKnob (*dampFreq, 2);
    pageKnob (*dampFactor, 3);
    pageKnob (*width, 4);
    // Early: the reflections over the middle three columns; under it the early part in order -
    // when it starts, its shape, how loud it is
    field (*erDisplay, 1, 3);
    pageKnob (*earlyPredelay, 0);
    pageKnob (*earlyAttack, 1);
    pageKnob (*earlyTime, 2);
    pageKnob (*earlySlope, 3);
    pageKnob (*earlyPageLevel, 4);
    // EQ: the display over four columns, the cut filter in the fifth
    meters->setBounds (pa.getX(), pa.getY(), colX (4) - gutter / 2 - pa.getX(), pa.getHeight());
    outFreq->setBounds (colC (4) - 38, pa.getY() + 4, 76, 88);
    filterButtons->setBounds (colC (4) - 58, pa.getBottom() - 6 - 56, 116, 56);

    for (ui::Page* pg : { (ui::Page*) storePage.get(), (ui::Page*) prefPage.get(), (ui::Page*) infoPage.get() })
        pg->setBounds (0, 0, kBaseW, kBaseH);
}

void ConcertPHXEditor::showSubpage (int i)
{
    proc.subpage = juce::jlimit (0, kNumPages - 1, i);
    for (int k = 0; k < kNumPages; ++k)
    {
        for (auto* c : pageComponents[k])
            c->setVisible (k == proc.subpage);
        pageButtons[k].setToggleState (k == proc.subpage, juce::dontSendNotification);
    }
}

void ConcertPHXEditor::showPage (ui::Page* p)
{
    for (ui::Page* pg : { (ui::Page*) storePage.get(), (ui::Page*) prefPage.get(), (ui::Page*) infoPage.get() })
        pg->setVisible (pg == p);
    activePage = p;
    if (p != nullptr) p->toFront (true);
    else grabKeyboardFocus();
}

// ---------------------------------------------------------------------------
void ConcertPHXEditor::refreshKeywordBox()
{
    auto& lib = PresetLibrary::get();
    keywords = lib.keywordList();
    keywordBox.clear (juce::dontSendNotification);
    keywordBox.addItemList (keywords, 1);
    int idx = keywords.indexOf (proc.currentKeyword);
    if (idx < 0) idx = 0;
    keywordBox.setSelectedItemIndex (idx, juce::dontSendNotification);
    if (proc.presetMissing)
        keywordBox.setText ("(Missing Preset)", juce::dontSendNotification);
    refreshPresetBox();
}

void ConcertPHXEditor::refreshPresetBox()
{
    presetsInKeyword = PresetLibrary::get().presetsFor (keywordBox.getText());
    presetBox.clear (juce::dontSendNotification);
    int sel = -1;
    juce::String lastGroup;
    for (int i = 0; i < (int) presetsInKeyword.size(); ++i)
    {
        auto* p = presetsInKeyword[(size_t) i];
        presetBox.addItem (p->name, i + 1);
        if (p->name == proc.currentPreset && sel < 0) sel = i;
    }
    if (sel >= 0) presetBox.setSelectedItemIndex (sel, juce::dontSendNotification);
    else presetBox.setText (proc.presetMissing ? "(" + proc.currentPreset + ")" : proc.currentPreset, juce::dontSendNotification);
}

void ConcertPHXEditor::selectKeyword (int index, bool allowLoad)
{
    if (index < 0 || index >= keywords.size()) return;
    keywordBox.setSelectedItemIndex (index, juce::dontSendNotification);
    proc.currentKeyword = keywords[index];
    refreshPresetBox();
    if (allowLoad && GlobalPrefs::get().loadOnKeyword() && ! presetsInKeyword.empty())
    {
        const bool already = std::any_of (presetsInKeyword.begin(), presetsInKeyword.end(),
                                          [this] (auto* p) { return p->name == proc.currentPreset; });
        if (! already) selectPreset (0);
    }
}

void ConcertPHXEditor::selectPreset (int index)
{
    if (index < 0 || index >= (int) presetsInKeyword.size()) return;
    proc.loadPreset (*presetsInKeyword[(size_t) index], keywordBox.getText());
    presetBox.setSelectedItemIndex (index, juce::dontSendNotification);
    updateEditState();
}

void ConcertPHXEditor::stepPreset (int d)
{
    if (presetsInKeyword.empty()) return;
    const int cur = presetBox.getSelectedItemIndex();
    selectPreset (juce::jlimit (0, (int) presetsInKeyword.size() - 1, cur < 0 ? 0 : cur + d));
}

void ConcertPHXEditor::stepGroup (int d)
{
    if (presetsInKeyword.empty()) return;
    int i = juce::jmax (0, presetBox.getSelectedItemIndex());
    const auto g0 = presetsInKeyword[(size_t) i]->group;
    while (i >= 0 && i < (int) presetsInKeyword.size() && presetsInKeyword[(size_t) i]->group == g0) i += d;
    if (d < 0 && i >= 0)
    {
        const auto g1 = presetsInKeyword[(size_t) i]->group;
        while (i > 0 && presetsInKeyword[(size_t) (i - 1)]->group == g1) --i;
    }
    selectPreset (juce::jlimit (0, (int) presetsInKeyword.size() - 1, i));
}

void ConcertPHXEditor::stepKeyword (int d)
{
    selectKeyword (juce::jlimit (0, keywords.size() - 1, keywordBox.getSelectedItemIndex() + d), true);
}

bool ConcertPHXEditor::keyPressed (const juce::KeyPress& k)
{
    if (activePage != nullptr && k == juce::KeyPress::escapeKey) { showPage (nullptr); return true; }
    if (activePage != nullptr || searchField.hasKeyboardFocus (true)) return false;
    if (k == juce::KeyPress::upKey) { stepKeyword (-1); return true; }
    if (k == juce::KeyPress::downKey) { stepKeyword (1); return true; }
    if (k == juce::KeyPress::leftKey) { stepPreset (-1); return true; }
    if (k == juce::KeyPress::rightKey) { stepPreset (1); return true; }
    if (k == juce::KeyPress::pageUpKey) { stepGroup (-1); return true; }
    if (k == juce::KeyPress::pageDownKey) { stepGroup (1); return true; }
    return false;
}

void ConcertPHXEditor::runSearch()
{
    auto& lib = PresetLibrary::get();
    const int n = lib.search (searchField.getText());
    searchButton.triggerClick();
    if (n > 0)
    {
        keywords = lib.keywordList();
        keywordBox.clear (juce::dontSendNotification);
        keywordBox.addItemList (keywords, 1);
        selectKeyword (keywords.indexOf (PresetLibrary::kSearch), false);
        flash (juce::String (n) + " presets found");
    }
    else
    {
        flash ("Nothing found");
        refreshKeywordBox();
    }
}

void ConcertPHXEditor::flash (const juce::String& msg)
{
    flashText = msg;
    flashCountdown = 30;
    content.repaint();
}

// ---------------------------------------------------------------------------
void ConcertPHXEditor::updateTooltips()
{
    const bool on = GlobalPrefs::get().tooltips();
    if (on && tooltipWindow == nullptr)
        tooltipWindow = std::make_unique<juce::TooltipWindow> (&content, 700);
    else if (! on)
        tooltipWindow.reset();
}

void ConcertPHXEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    updateTooltips();
    if (prefPage) prefPage->repaint();
}

void ConcertPHXEditor::updateEditState()
{
    const bool modified = proc.isModified();
    reloadButton.setEnabled (modified);
    compareButton.setEnabled (modified || proc.isComparing());
    compareButton.setToggleState (proc.isComparing(), juce::dontSendNotification);
    const bool fav = PresetLibrary::get().isFavorite (proc.currentPreset);
    if (favoriteButton.getProperties()["icon"].toString() != (fav ? "starOn" : "star"))
    {
        favoriteButton.getProperties().set ("icon", fav ? "starOn" : "star");
        favoriteButton.repaint();
    }
    for (auto* c : { (juce::Component*) earlyLevel.get(), (juce::Component*) reverbLevel.get(), (juce::Component*) outFreq.get(),
                     (juce::Component*) predelay.get(), (juce::Component*) reverbTime.get(), (juce::Component*) filterButtons.get(),
                     (juce::Component*) reverbType.get(), (juce::Component*) width.get() })
        c->setEnabled (! proc.isComparing());
    for (auto& pg : pageComponents)
        for (auto* c : pg)
            c->setEnabled (! proc.isComparing());
    presetBox.setAlpha (proc.presetMissing ? 0.6f : 1.0f);
}

void ConcertPHXEditor::updateHeardDecay()
{
    const float d = fx::heardDecaySeconds (P (fx::kReverbType).getValue(), P (fx::kReverbSize).getValue(), P (fx::kReverbTime).getValue());
    juce::String s;
    if (d > 0.0f)
        s = juce::String (juce::CharPointer_UTF8 ("\xe2\x89\x88 ")) + juce::String (d, d < 10.0f ? 2 : d < 100.0f ? 1 : 0) + " s heard";
    reverbTime->setSubText (s);
}

void ConcertPHXEditor::timerCallback()
{
    bool changed = false;
    for (int i = 0; i < fx::kNumDspParams; ++i)
    {
        const float v = proc.apvts.getRawParameterValue (fx::paramInfo (i).id)->load();
        if (v != lastValues[(size_t) i]) { lastValues[(size_t) i] = v; changed = true; }
    }
    if (changed)
    {
        if (GlobalPrefs::get().displayPresetFromAutomation())
        {
            const auto before = proc.currentPreset;
            proc.matchPresetFromParameters();
            if (before != proc.currentPreset) refreshPresetBox();
        }
        envDisplay->refresh();
        erDisplay->refresh();
        balanceDisplay->refresh();
        updateHeardDecay();
    }
    updateEditState();
    if (flashCountdown > 0 && --flashCountdown == 0)
        content.repaint();
}
