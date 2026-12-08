// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "PresetLibrary.h"

#include "BinaryData.h"

namespace
{
// search synonyms (all variants map to the first word)
const char* const kSynonyms[][8] = {
    { "dark", "drk", nullptr },
    { "light", "lite", nullptr },
    { "narrow", "narr", nullptr },
    { "wide", "wid", nullptr },
    { "chamber", "chamb", "chmb", "cham", nullptr },
    { "large", "lge", "lrg", nullptr },
    { "medium", "med", nullptr },
    { "small", "sml", "smll", "tiny", nullptr },
    { "vocal", "voc", "vocl", nullptr },
    { "percussion", "perc", "percuss", nullptr },
    { "drum", "drums", "drm", "drms", nullptr },
    { "short", "shrt", nullptr },
    { "gated", "gate", nullptr },
    { "guitar", "guit", "gtar", nullptr },
    { "church", "cathedral", "chrch", nullptr },
    { "car", "auto", "automobile", nullptr },
    { "snare", "snre", "snar", nullptr },
    { "post", "adr", nullptr },
    { "string", "strings", "violin", "viola", "cello", "violoncello", "contrabass", nullptr },
};
} // namespace

PresetLibrary& PresetLibrary::get()
{
    static PresetLibrary lib;
    return lib;
}

PresetLibrary::PresetLibrary()
{
    loadFactory();
    loadFavorites();
    reloadUser();
}

juce::File PresetLibrary::appFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
                    .getChildFile ("Application Support")
#endif
        ;
    auto f = base.getChildFile ("ConcertPHX"); // folder name kept from before the rename to Concert-PHX
    if (! f.isDirectory())
    {
        // the product was called Feen-X Reverb before: take over user presets, favourites and preferences
        const auto old = base.getChildFile ("Feen-X").getChildFile ("Reverb");
        if (old.isDirectory())
            old.copyDirectoryTo (f);
    }
    f.createDirectory();
    return f;
}

juce::File PresetLibrary::userFolder()
{
    auto f = appFolder().getChildFile ("User");
    f.createDirectory();
    return f;
}

void PresetLibrary::loadFactory()
{
    auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::presets_json, BinaryData::presets_jsonSize));
    if (auto* kws = json["keywords"].getArray())
        for (auto& k : *kws)
            factoryKeywords.add (k.toString());
    if (auto* arr = json["presets"].getArray())
    {
        factoryPresets.reserve ((size_t) arr->size());
        for (auto& p : *arr)
        {
            Preset pr;
            pr.name = p["name"].toString();
            pr.group = p["group"].toString();
            if (auto* k = p["keywords"].getArray())
                for (auto& x : *k)
                    pr.keywords.add (x.toString());
            if (auto* v = p["values"].getArray())
                for (int i = 0; i < fx::kNumDspParams && i < v->size(); ++i)
                    pr.values[(size_t) i] = (float) (double) (*v)[i];
            factoryPresets.push_back (std::move (pr));
        }
    }
}

void PresetLibrary::loadFavorites()
{
    favorites.clear();
    auto f = appFolder().getChildFile ("Favorites.txt");
    if (f.existsAsFile())
        favorites.addLines (f.loadFileAsString());
    favorites.removeEmptyStrings();
}

void PresetLibrary::saveFavorites() const
{
    appFolder().getChildFile ("Favorites.txt").replaceWithText (favorites.joinIntoString ("\n"));
}

void PresetLibrary::setFavorite (const juce::String& name, bool on)
{
    if (on) favorites.addIfNotAlreadyThere (name);
    else favorites.removeString (name);
    saveFavorites();
}

void PresetLibrary::writeEq (juce::XmlElement& xml, const fx::EqSettings& eq)
{
    xml.setAttribute (kEqOnId, eq.on);
    for (int b = 0; b < fx::kEqBands; ++b)
    {
        xml.setAttribute (eqId (b, "Freq"), eq.bands[(size_t) b].freq);
        xml.setAttribute (eqId (b, "Gain"), eq.bands[(size_t) b].gainDb);
        xml.setAttribute (eqId (b, "Q"), eq.bands[(size_t) b].q);
    }
}

fx::EqSettings PresetLibrary::readEq (const juce::XmlElement& xml)
{
    fx::EqSettings eq;
    eq.on = xml.getBoolAttribute (kEqOnId, eq.on);
    for (int b = 0; b < fx::kEqBands; ++b)
    {
        auto& band = eq.bands[(size_t) b];
        band.freq = xml.getDoubleAttribute (eqId (b, "Freq"), band.freq);
        band.gainDb = xml.getDoubleAttribute (eqId (b, "Gain"), band.gainDb);
        band.q = xml.getDoubleAttribute (eqId (b, "Q"), band.q);
    }
    return eq;
}

bool PresetLibrary::readUserFile (const juce::File& f, Preset& out)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("FEENX_PRESET"))
        return false;
    out.name = xml->getStringAttribute ("name", f.getFileNameWithoutExtension());
    out.group = out.name;
    out.isUser = true;
    out.file = f;
    for (int i = 0; i < fx::kNumDspParams; ++i)
        out.values[(size_t) i] = (float) xml->getDoubleAttribute (fx::paramInfo (i).id, fx::paramInfo (i).defaultValue);
    out.eq = readEq (*xml); // presets saved before the EQ existed: flat
    for (auto* k : xml->getChildWithTagNameIterator ("KEYWORD"))
        out.keywords.add (k->getStringAttribute ("name"));
    return true;
}

bool PresetLibrary::writeUserFile (const juce::File& f, const Preset& p)
{
    juce::XmlElement xml ("FEENX_PRESET");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("name", p.name);
    for (int i = 0; i < fx::kNumDspParams; ++i)
        xml.setAttribute (fx::paramInfo (i).id, (double) p.values[(size_t) i]);
    writeEq (xml, p.eq);
    for (auto& k : p.keywords)
        xml.createNewChildElement ("KEYWORD")->setAttribute ("name", k);
    return xml.writeTo (f);
}

void PresetLibrary::reloadUser()
{
    userPresets.clear();
    userKeywords.clear();
    for (auto& f : userFolder().findChildFiles (juce::File::findFiles, false, "*.xml"))
    {
        Preset p;
        if (readUserFile (f, p))
        {
            for (auto& k : p.keywords)
                if (! factoryKeywords.contains (k))
                    userKeywords.addIfNotAlreadyThere (k);
            userPresets.push_back (std::move (p));
        }
    }
    std::sort (userPresets.begin(), userPresets.end(),
               [] (const Preset& a, const Preset& b) { return a.name.compareNatural (b.name) < 0; });
    userKeywords.sortNatural();
}

juce::StringArray PresetLibrary::keywordList() const
{
    juce::StringArray k;
    k.add (kAll);
    k.add (kFavorites);
    k.add (kUser);
    if (! searchResults.isEmpty())
        k.add (kSearch);
    k.addArray (factoryKeywords);
    k.addArray (userKeywords);
    return k;
}

juce::StringArray PresetLibrary::allKeywordsForStore() const
{
    juce::StringArray k (factoryKeywords);
    k.addArray (userKeywords);
    return k;
}

std::vector<const PresetLibrary::Preset*> PresetLibrary::presetsFor (const juce::String& keyword) const
{
    std::vector<const Preset*> out;
    auto addAll = [&] (const std::vector<Preset>& v, auto pred)
    {
        for (auto& p : v)
            if (pred (p))
                out.push_back (&p);
    };
    if (keyword == kAll)
    {
        addAll (factoryPresets, [] (const Preset&) { return true; });
        addAll (userPresets, [] (const Preset&) { return true; });
    }
    else if (keyword == kUser)
        addAll (userPresets, [] (const Preset&) { return true; });
    else if (keyword == kFavorites)
    {
        addAll (factoryPresets, [&] (const Preset& p) { return favorites.contains (p.name); });
        addAll (userPresets, [&] (const Preset& p) { return favorites.contains (p.name); });
    }
    else if (keyword == kSearch)
    {
        for (auto& n : searchResults)
            if (auto* p = find (n))
                out.push_back (p);
    }
    else
    {
        addAll (factoryPresets, [&] (const Preset& p) { return p.keywords.contains (keyword); });
        addAll (userPresets, [&] (const Preset& p) { return p.keywords.contains (keyword); });
    }
    return out;
}

const PresetLibrary::Preset* PresetLibrary::find (const juce::String& name, bool preferUser) const
{
    const Preset* f = nullptr;
    for (auto& p : factoryPresets)
        if (p.name == name) { f = &p; break; }
    for (auto& p : userPresets)
        if (p.name == name && (preferUser || f == nullptr))
            return &p;
    return f;
}

juce::String PresetLibrary::canonical (const juce::String& wordIn)
{
    auto w = wordIn.toLowerCase().removeCharacters ("()");
    for (auto& row : kSynonyms)
        for (int i = 0; row[i] != nullptr; ++i)
            if (w == row[i])
                return row[0];
    return w;
}

int PresetLibrary::search (const juce::String& query)
{
    juce::StringArray any, must, mustNot;
    juce::StringArray toks;
    toks.addTokens (query, " ,", "\"");
    toks.removeEmptyStrings();
    for (auto t : toks)
    {
        if (t.startsWithChar ('+')) must.add (canonical (t.substring (1)));
        else if (t.startsWithChar ('-')) mustNot.add (canonical (t.substring (1)));
        else any.add (canonical (t));
    }
    auto matches = [] (const Preset& p, const juce::String& w)
    {
        juce::StringArray words;
        words.addTokens (p.name + " " + p.keywords.joinIntoString (" "), " ()-:", "");
        for (auto& x : words)
            if (canonical (x) == w || canonical (x).startsWith (w))
                return true;
        return false;
    };
    searchResults.clear();
    auto test = [&] (const Preset& p)
    {
        for (auto& w : must) if (! matches (p, w)) return false;
        for (auto& w : mustNot) if (matches (p, w)) return false;
        if (any.isEmpty()) return ! must.isEmpty();
        for (auto& w : any) if (matches (p, w)) return true;
        return false;
    };
    for (auto& p : factoryPresets) if (test (p)) searchResults.addIfNotAlreadyThere (p.name);
    for (auto& p : userPresets) if (test (p)) searchResults.addIfNotAlreadyThere (p.name);
    return searchResults.size();
}

bool PresetLibrary::saveUser (const juce::String& name, const juce::StringArray& keywords,
                              const std::array<float, fx::kNumDspParams>& values, const fx::EqSettings& eq, bool replace)
{
    auto file = userFolder().getChildFile (juce::File::createLegalFileName (name) + ".xml");
    if (file.existsAsFile() && ! replace)
        return false;
    Preset p;
    p.name = name;
    p.keywords = keywords;
    p.values = values;
    p.eq = eq;
    const bool ok = writeUserFile (file, p);
    reloadUser();
    return ok;
}

bool PresetLibrary::deleteUser (const juce::StringArray& names)
{
    bool ok = true;
    for (auto& n : names)
        for (auto& p : userPresets)
            if (p.name == n)
                ok &= p.file.deleteFile();
    reloadUser();
    return ok;
}

int PresetLibrary::exportUser (const juce::StringArray& names, const juce::File& folder, bool replaceExisting)
{
    int n = 0;
    for (auto& p : userPresets)
        if (names.contains (p.name))
        {
            auto dst = folder.getChildFile (p.file.getFileName());
            if (dst.existsAsFile() && ! replaceExisting)
                continue;
            n += p.file.copyFileTo (dst) ? 1 : 0;
        }
    return n;
}

int PresetLibrary::importFiles (const juce::Array<juce::File>& files, bool replaceExisting)
{
    int n = 0;
    for (auto& f : files)
    {
        Preset p;
        if (readUserFile (f, p))
        {
            auto dst = userFolder().getChildFile (f.getFileName());
            if (dst.existsAsFile() && ! replaceExisting)
                continue;
            n += f.copyFileTo (dst) ? 1 : 0;
        }
        else if (readPhoenixFile (f, p))
        {
            // converted into a Concert-PHX user preset
            auto dst = userFolder().getChildFile (juce::File::createLegalFileName (p.name) + ".xml");
            if (dst.existsAsFile() && ! replaceExisting)
                continue;
            n += writeUserFile (dst, p) ? 1 : 0;
        }
    }
    reloadUser();
    return n;
}

// ---------------------------------------------------------------------------
// PhoenixVerb user presets

juce::File PresetLibrary::phoenixUserFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
        .getChildFile ("Application Support")
#endif
        .getChildFile ("ExponentialAudio").getChildFile ("PhoenixVerb").getChildFile ("User");
}

namespace
{
// attribute names of the 22 parameters in a PhoenixVerb preset file (same order as fx::ParamId)
const char* const kPhoenixAttr[fx::kNumDspParams] = {
    "Mix", "Diffusion", "Diffuser_Type", "Diffuser_Size", "Predelay", "Early_Attack", "Early_Time", "Early_Slope",
    "Envelope_Attack", "Envelope_Time", "Envelope_Slope", "Reverb_Size", "Reverb_Time", "Xover_Frequency",
    "Low_Mid_Balance", "Damp_Frequency", "Damping_Factor", "Early_Level", "Reverb_Level", "Width",
    "Output_Filter_Type", "Out_Frequency"
};

// attribute of the element or of the first descendant that has it
juce::String findAttribute (const juce::XmlElement& e, const juce::String& name)
{
    if (e.hasAttribute (name))
        return e.getStringAttribute (name);
    for (auto* c : e.getChildIterator())
        if (auto v = findAttribute (*c, name); v.isNotEmpty())
            return v;
    return {};
}

bool isPlainNumber (const juce::String& s)
{
    const auto t = s.trim();
    return t.isNotEmpty() && t.containsOnly ("0123456789.-+eE");
}

// a value as written in the file: a normalised number, or a display text ("32.0 Meters", "Darkest" ...)
float phoenixValue (int param, const juce::String& raw, bool normalised)
{
    auto s = raw.trim();
    if (normalised && isPlainNumber (s))
        return juce::jlimit (0.0f, 1.0f, s.getFloatValue());
    // display texts of the older plugin that Concert-PHX words differently
    const auto low = s.toLowerCase();
    if (param == fx::kDampFactor)
    {
        if (low.contains ("darkest")) return fx::normalisedForStep (param, 0);
        if (low.contains ("lightest")) return fx::normalisedForStep (param, 10);
    }
    if (param == fx::kWidth)
    {
        if (low == "minus") return fx::normalisedForStep (param, 1);
        if (low == "plus") return fx::normalisedForStep (param, 3);
    }
    if (param == fx::kLowMidBalance)
        s = s.upToFirstOccurrenceOf ("(", false, false).trim(); // "36 (Low)": the plain value
    return fx::normalisedFromText (param, s.toStdString());
}
} // namespace

bool PresetLibrary::readPhoenixFile (const juce::File& f, Preset& out)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || xml->hasTagName ("FEENX_PRESET"))
        return false;
    const auto plugin = findAttribute (*xml, "PLUGIN_NAME");
    int found = 0;
    bool allUnit = true;
    for (auto* a : kPhoenixAttr)
        if (auto v = findAttribute (*xml, a); v.isNotEmpty())
        {
            ++found;
            allUnit = allUnit && isPlainNumber (v) && v.getFloatValue() >= 0.0f && v.getFloatValue() <= 1.0f;
        }
    // a preset of PhoenixVerb: its name in PLUGIN_NAME, or most of its parameters
    if (! (plugin.containsIgnoreCase ("phoenix") && found > 0) && found < fx::kNumDspParams / 2)
        return false;

    out = {};
    out.name = findAttribute (*xml, "PRESET_NAME");
    if (out.name.isEmpty())
        out.name = f.getFileNameWithoutExtension();
    out.group = out.name;
    out.isUser = true;
    for (int i = 0; i < fx::kNumDspParams; ++i)
    {
        out.values[(size_t) i] = fx::paramInfo (i).defaultValue;
        if (auto v = findAttribute (*xml, kPhoenixAttr[i]); v.isNotEmpty())
        {
            const float n = phoenixValue (i, v, allUnit);
            if (n >= 0.0f)
                out.values[(size_t) i] = n;
        }
    }
    // keywords: KEYWORD_... attributes; every import also gets the keyword "PhoenixVerb"
    std::function<void (const juce::XmlElement&)> keywords = [&] (const juce::XmlElement& e)
    {
        for (int a = 0; a < e.getNumAttributes(); ++a)
            if (e.getAttributeName (a).startsWith ("KEYWORD_") && e.getAttributeValue (a).trim().isNotEmpty())
                out.keywords.addIfNotAlreadyThere (e.getAttributeValue (a).trim());
        for (auto* c : e.getChildIterator())
            keywords (*c);
    };
    keywords (*xml);
    out.keywords.addIfNotAlreadyThere (kPhoenixKeyword);
    return true;
}
