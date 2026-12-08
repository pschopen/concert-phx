// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once

#include "PresetLibrary.h"

#include <juce_data_structures/juce_data_structures.h>

// Settings shared by all instances
class GlobalPrefs : public juce::ChangeBroadcaster
{
public:
    static GlobalPrefs& get()
    {
        static GlobalPrefs p;
        return p;
    }

    bool tooltips() const { return getBool ("tooltips", true); }
    bool loadOnKeyword() const { return getBool ("loadOnKeyword", true); }
    bool displayPresetFromAutomation() const { return getBool ("displayPreset", false); }
    bool restoreMissingPresets() const { return getBool ("restoreMissing", true); }
    bool evenPowerMix() const { return getBool ("evenPowerMix", true); }
    bool clearTailsOnRelocate() const { return getBool ("clearTails", true); }
    float thresholdDb() const { return (float) props.getDoubleValue ("thresholdDb", -108.0); }

    void set (const juce::String& key, const juce::var& v)
    {
        props.setValue (key, v);
        props.saveIfNeeded();
        sendChangeMessage();
    }

private:
    GlobalPrefs() : props (PresetLibrary::appFolder().getChildFile ("Prefs.xml"), options()) {}
    static juce::PropertiesFile::Options options()
    {
        juce::PropertiesFile::Options o;
        o.storageFormat = juce::PropertiesFile::storeAsXML;
        return o;
    }
    bool getBool (const char* k, bool def) const { return props.getBoolValue (k, def); }

    mutable juce::PropertiesFile props;
};
