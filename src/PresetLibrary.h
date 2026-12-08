// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once

#include "dsp/Eq.h"
#include "dsp/Params.h"

#include <juce_core/juce_core.h>

#include <array>
#include <vector>

// Factory + user presets, keywords, favourites and search.
class PresetLibrary
{
public:
    struct Preset
    {
        juce::String name;
        juce::String group;               // for Page Up / Page Down
        juce::StringArray keywords;
        std::array<float, fx::kNumDspParams> values {};
        fx::EqSettings eq;                // factory presets: flat bands
        bool isUser = false;
        juce::File file;                  // user presets only
    };

    static constexpr const char* kAll = "All Presets";
    static constexpr const char* kFavorites = "Favorites";
    static constexpr const char* kUser = "User";
    static constexpr const char* kSearch = "Search Results";

    static PresetLibrary& get();

    // EQ parameter / attribute names: eqOn, eq1Freq, eq1Gain, eq1Q ... eq5Q
    static constexpr const char* kEqOnId = "eqOn";
    static juce::String eqId (int band, const char* what) { return "eq" + juce::String (band + 1) + what; }
    static void writeEq (juce::XmlElement& xml, const fx::EqSettings& eq);
    static fx::EqSettings readEq (const juce::XmlElement& xml); // missing attributes: defaults (flat)

    void reloadUser();

    const std::vector<Preset>& factory() const { return factoryPresets; }
    const std::vector<Preset>& user() const { return userPresets; }

    // keyword list in menu order
    juce::StringArray keywordList() const;
    // presets for a keyword (pointers stay valid until reloadUser())
    std::vector<const Preset*> presetsFor (const juce::String& keyword) const;
    const Preset* find (const juce::String& name, bool preferUser = false) const;

    // favourites
    bool isFavorite (const juce::String& name) const { return favorites.contains (name); }
    void setFavorite (const juce::String& name, bool on);

    // search: words OR, +word AND, -word NOT; synonyms understood
    int search (const juce::String& query);
    bool hasSearchResults() const { return ! searchResults.isEmpty(); }

    // user preset management
    bool saveUser (const juce::String& name, const juce::StringArray& keywords,
                   const std::array<float, fx::kNumDspParams>& values, const fx::EqSettings& eq, bool replace);
    bool deleteUser (const juce::StringArray& names);
    int exportUser (const juce::StringArray& names, const juce::File& folder, bool replaceExisting);
    int importFiles (const juce::Array<juce::File>& files, bool replaceExisting);
    juce::StringArray allKeywordsForStore() const;

    static juce::File userFolder();
    static juce::File appFolder();

    // User presets saved in PhoenixVerb (XML files, same parameters): read for import.
    // The folder where PhoenixVerb keeps them (may not exist).
    static juce::File phoenixUserFolder();
    static bool readPhoenixFile (const juce::File& f, Preset& out);
    static constexpr const char* kPhoenixKeyword = "PhoenixVerb";

private:
    PresetLibrary();
    void loadFactory();
    void loadFavorites();
    void saveFavorites() const;
    static bool readUserFile (const juce::File& f, Preset& out);
    static bool writeUserFile (const juce::File& f, const Preset& p);
    static juce::String canonical (const juce::String& word);

    std::vector<Preset> factoryPresets, userPresets;
    juce::StringArray factoryKeywords, userKeywords, favorites, searchResults;
};
