// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "PluginProcessor.h"
#include <ctime>
#include "GlobalPrefs.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout ConcertPHXProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < fx::kNumDspParams; ++i)
    {
        const auto& info = fx::paramInfo (i);
        auto attrs = juce::AudioParameterFloatAttributes()
                         .withStringFromValueFunction ([i] (float v, int) { return juce::String (fx::displayText (i, v)); })
                         .withValueFromStringFunction ([i] (const juce::String& s)
                                                       {
                                                           const float v = fx::normalisedFromText (i, s.toStdString());
                                                           return v < 0.0f ? 0.0f : v;
                                                       });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { info.id, 1 }, info.name,
                                                                 juce::NormalisableRange<float> (0.0f, 1.0f),
                                                                 info.defaultValue, attrs));
    }

    // 5-band EQ
    auto hz = [] (float v, int) { return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
    auto num = [] (const juce::String& t) { return t.retainCharacters ("0123456789.-").getFloatValue() * (t.containsIgnoreCase ("k") ? 1000.0f : 1.0f); };
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kEqOnId, 1 }, "EQ On", true));
    for (int b = 0; b < fx::kEqBands; ++b)
    {
        const auto name = "EQ " + juce::String (b + 1) + " ";
        juce::NormalisableRange<float> fr (20.0f, 20000.0f);
        fr.setSkewForCentre (632.0f); // geometric centre of 20 Hz .. 20 kHz
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { eqId (b, "Freq"), 1 }, name + "Freq", fr, (float) fx::kEqDefaultFreq[b],
                                                                 juce::AudioParameterFloatAttributes().withStringFromValueFunction (hz).withValueFromStringFunction (num)));
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { eqId (b, "Gain"), 1 }, name + "Gain",
                                                                 juce::NormalisableRange<float> (-kEqMaxGain, kEqMaxGain), 0.0f,
                                                                 juce::AudioParameterFloatAttributes()
                                                                     .withStringFromValueFunction ([] (float v, int) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; })
                                                                     .withValueFromStringFunction (num)));
        juce::NormalisableRange<float> qr (0.3f, 6.0f);
        qr.setSkewForCentre (1.34f);
        const bool shelf = fx::eqBandType (b) != fx::eqBell;
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { eqId (b, "Q"), 1 }, name + "Q", qr, shelf ? 0.71f : 1.0f,
                                                                 juce::AudioParameterFloatAttributes()
                                                                     .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); })
                                                                     .withValueFromStringFunction (num)));
    }
    return layout;
}

fx::EqSettings ConcertPHXProcessor::currentEq() const
{
    fx::EqSettings eq;
    eq.on = eqOnRaw->load() > 0.5f;
    for (int b = 0; b < fx::kEqBands; ++b)
        eq.bands[(size_t) b] = { eqFreqRaw[(size_t) b]->load(), eqGainRaw[(size_t) b]->load(), eqQRaw[(size_t) b]->load() };
    return eq;
}

void ConcertPHXProcessor::applyEq (const fx::EqSettings& eq)
{
    auto put = [this] (const juce::String& id, float plain)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
            p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (plain)));
    };
    put (kEqOnId, eq.on ? 1.0f : 0.0f);
    for (int b = 0; b < fx::kEqBands; ++b)
    {
        put (eqId (b, "Freq"), (float) eq.bands[(size_t) b].freq);
        put (eqId (b, "Gain"), (float) eq.bands[(size_t) b].gainDb);
        put (eqId (b, "Q"), (float) eq.bands[(size_t) b].q);
    }
}

juce::StringArray ConcertPHXProcessor::eqParamIds()
{
    juce::StringArray ids { kEqOnId };
    for (int b = 0; b < fx::kEqBands; ++b)
        for (auto* w : { "Freq", "Gain", "Q" })
            ids.add (eqId (b, w));
    return ids;
}

ConcertPHXProcessor::ConcertPHXProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FEENX", createLayout())
{
    for (int i = 0; i < fx::kNumDspParams; ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (fx::paramInfo (i).id);
        presetValues[(size_t) i] = fx::paramInfo (i).defaultValue;
    }
    eqOnRaw = apvts.getRawParameterValue (kEqOnId);
    for (int b = 0; b < fx::kEqBands; ++b)
    {
        eqFreqRaw[(size_t) b] = apvts.getRawParameterValue (eqId (b, "Freq"));
        eqGainRaw[(size_t) b] = apvts.getRawParameterValue (eqId (b, "Gain"));
        eqQRaw[(size_t) b] = apvts.getRawParameterValue (eqId (b, "Q"));
    }
}

bool ConcertPHXProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out == juce::AudioChannelSet::stereo())
        return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
    if (out == juce::AudioChannelSet::mono())
        return in == juce::AudioChannelSet::mono();
    return false;
}

void ConcertPHXProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // the tank modulation is seeded from the wall clock (1 s resolution)
    engine.setModulationSeed ((uint32_t) std::time (nullptr));
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.getLatencySamples());
    work.setSize (2, std::max (samplesPerBlock, 16));
    quietSamples = 0;
}

void ConcertPHXProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (work.getNumSamples() < n)
        work.setSize (2, n, false, false, true);

    auto& prefs = GlobalPrefs::get();
    engine.setEvenPowerMix (prefs.evenPowerMix());
    for (int i = 0; i < fx::kNumDspParams; ++i)
        engine.setParameter (i, raw[(size_t) i]->load (std::memory_order_relaxed));
    engine.setEqEnabled (eqOnRaw->load() > 0.5f);
    for (int b = 0; b < fx::kEqBands; ++b)
        engine.setEqBand (b, eqFreqRaw[(size_t) b]->load(), eqGainRaw[(size_t) b]->load(), eqQRaw[(size_t) b]->load());

    // tails cleared when the host relocates (preference)
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto t = pos->getTimeInSamples())
            {
                if (pos->getIsPlaying() && lastHostPos >= 0 && std::llabs (*t - lastHostPos) > 4 && prefs.clearTailsOnRelocate())
                    engine.reset();
                lastHostPos = pos->getIsPlaying() ? *t + n : -1;
            }

    // input to stereo work buffer
    for (int c = 0; c < 2; ++c)
        work.copyFrom (c, 0, buffer, std::min (c, numIn - 1), 0, n);
    float inPk[2];
    for (int c = 0; c < 2; ++c)
        inPk[c] = work.getMagnitude (c, 0, n);

    // processing threshold: stop when input and tail are below the threshold
    const float thr = juce::Decibels::decibelsToGain (prefs.thresholdDb());
    const bool inputQuiet = std::max (inPk[0], inPk[1]) < thr;
    if (inputQuiet)
        quietSamples += n;
    else
    {
        if (suspended.load())
            engine.reset();
        quietSamples = 0;
        suspended = false;
    }

    if (! suspended.load())
    {
        engine.process (work.getWritePointer (0), work.getWritePointer (1), n);
        const float outPk = std::max (work.getMagnitude (0, 0, n), work.getMagnitude (1, 0, n));
        if (inputQuiet && quietSamples > (int) getSampleRate() / 10 && outPk < thr)
            suspended = true;
    }
    else
    {
        // suspended: pass the (latency-free) dry signal only
        const float mix = raw[fx::kMix]->load();
        const float dry = prefs.evenPowerMix() ? std::cos (mix * juce::MathConstants<float>::halfPi) : 1.0f - mix;
        work.applyGain (mix >= 1.0f ? 0.0f : dry);
    }

    if (numOut == 1)
    {
        buffer.copyFrom (0, 0, work, 0, 0, n);
        buffer.addFrom (0, 0, work, 1, 0, n);
        buffer.applyGain (0, 0, n, 0.5f);
    }
    else
        for (int c = 0; c < numOut; ++c)
            buffer.copyFrom (c, 0, work, std::min (c, 1), 0, n);

    for (int c = 0; c < 2; ++c)
    {
        inPeak[c] = std::max (inPeak[c].load(), inPk[c]);
        outPeak[c] = std::max (outPeak[c].load(), buffer.getMagnitude (std::min (c, numOut - 1), 0, n));
    }
    if (spectrumOn)
    {
        int s1, z1, s2, z2;
        specFifo.prepareToWrite (n, s1, z1, s2, z2);
        const float* l = buffer.getReadPointer (0);
        const float* r = buffer.getReadPointer (std::min (1, numOut - 1));
        for (int i = 0; i < z1; ++i) specBuffer[(size_t) (s1 + i)] = 0.5f * (l[i] + r[i]);
        for (int i = 0; i < z2; ++i) specBuffer[(size_t) (s2 + i)] = 0.5f * (l[z1 + i] + r[z1 + i]);
        specFifo.finishedWrite (z1 + z2);
    }
}

// ---------------------------------------------------------------------------
std::array<float, fx::kNumDspParams> ConcertPHXProcessor::currentValues() const
{
    std::array<float, fx::kNumDspParams> v {};
    for (int i = 0; i < fx::kNumDspParams; ++i)
        v[(size_t) i] = raw[(size_t) i]->load();
    return v;
}

void ConcertPHXProcessor::setValue (int id, float v)
{
    if (auto* p = apvts.getParameter (fx::paramInfo (id).id))
        p->setValueNotifyingHost (v);
}

void ConcertPHXProcessor::loadPreset (const PresetLibrary::Preset& p, const juce::String& keyword)
{
    comparing = false;
    // Mix is deliberately not changed by preset loads (auditioning)
    for (int i = 0; i < fx::kNumDspParams; ++i)
        if (i != fx::kMix)
            setValue (i, p.values[(size_t) i]);
    presetValues = p.values;
    presetValues[fx::kMix] = raw[fx::kMix]->load();
    applyEq (p.eq);
    presetEq = p.eq;
    currentPreset = p.name;
    currentKeyword = keyword;
    presetMissing = false;
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void ConcertPHXProcessor::reloadPreset()
{
    comparing = false;
    for (int i = 0; i < fx::kNumDspParams; ++i)
        if (i != fx::kMix)
            setValue (i, presetValues[(size_t) i]);
    applyEq (presetEq);
}

void ConcertPHXProcessor::setComparing (bool on)
{
    if (on == comparing)
        return;
    if (on)
    {
        editedValues = currentValues();
        editedEq = currentEq();
        for (int i = 0; i < fx::kNumDspParams; ++i)
            if (i != fx::kMix)
                setValue (i, presetValues[(size_t) i]);
        applyEq (presetEq);
    }
    else
    {
        for (int i = 0; i < fx::kNumDspParams; ++i)
            if (i != fx::kMix)
                setValue (i, editedValues[(size_t) i]);
        applyEq (editedEq);
    }
    comparing = on;
}

bool ConcertPHXProcessor::isModified() const
{
    if (comparing)
        return true;
    for (int i = 0; i < fx::kNumDspParams; ++i)
        if (i != fx::kMix && std::abs (raw[(size_t) i]->load() - presetValues[(size_t) i]) > 1e-5f)
            return true;
    return ! currentEq().sameAs (presetEq);
}

void ConcertPHXProcessor::matchPresetFromParameters()
{
    const auto v = currentValues();
    auto& lib = PresetLibrary::get();
    auto test = [&] (const PresetLibrary::Preset& p)
    {
        for (int i = 0; i < fx::kNumDspParams; ++i)
            if (i != fx::kMix && std::abs (p.values[(size_t) i] - v[(size_t) i]) > 1e-4f)
                return false;
        return true;
    };
    for (auto* list : { &lib.factory(), &lib.user() })
        for (auto& p : *list)
            if (test (p) && p.name != currentPreset)
            {
                currentPreset = p.name;
                presetValues = p.values;
                presetValues[fx::kMix] = v[fx::kMix];
                presetEq = p.eq;
                return;
            }
}

// ---------------------------------------------------------------------------
void ConcertPHXProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("FEENX_STATE");
    xml.setAttribute ("version", 1);
    const auto v = comparing ? editedValues : currentValues();
    for (int i = 0; i < fx::kNumDspParams; ++i)
        xml.setAttribute (fx::paramInfo (i).id, (double) (i == fx::kMix ? raw[fx::kMix]->load() : v[(size_t) i]));
    xml.setAttribute ("preset", currentPreset);
    xml.setAttribute ("keyword", currentKeyword);
    auto* orig = xml.createNewChildElement ("PRESET_VALUES");
    for (int i = 0; i < fx::kNumDspParams; ++i)
        orig->setAttribute (fx::paramInfo (i).id, (double) presetValues[(size_t) i]);
    PresetLibrary::writeEq (*orig, presetEq);
    PresetLibrary::writeEq (xml, comparing ? editedEq : currentEq());
    xml.setAttribute ("subpage", subpage);
    xml.setAttribute ("uiScale", (double) uiScale);
    xml.setAttribute ("spectrum", spectrumOn);
    copyXmlToBinary (xml, dest);
}

void ConcertPHXProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("FEENX_STATE"))
        return;
    comparing = false;
    for (int i = 0; i < fx::kNumDspParams; ++i)
        setValue (i, (float) xml->getDoubleAttribute (fx::paramInfo (i).id, fx::paramInfo (i).defaultValue));
    currentPreset = xml->getStringAttribute ("preset", currentPreset);
    currentKeyword = xml->getStringAttribute ("keyword", currentKeyword);
    if (auto* orig = xml->getChildByName ("PRESET_VALUES"))
        for (int i = 0; i < fx::kNumDspParams; ++i)
            presetValues[(size_t) i] = (float) orig->getDoubleAttribute (fx::paramInfo (i).id, presetValues[(size_t) i]);
    // EQ (absent in states saved before it existed: flat)
    applyEq (PresetLibrary::readEq (*xml));
    presetEq = {};
    if (auto* origEq = xml->getChildByName ("PRESET_VALUES"))
        presetEq = PresetLibrary::readEq (*origEq);
    subpage = xml->getIntAttribute ("subpage", subpage);
    // older states only knew a 1x / 2x zoom switch
    uiScale = (float) xml->getDoubleAttribute ("uiScale", xml->getBoolAttribute ("zoom", false) ? 2.0 : 1.0);
    spectrumOn = xml->getBoolAttribute ("spectrum", false);

    auto& lib = PresetLibrary::get();
    presetMissing = lib.find (currentPreset) == nullptr;
    if (presetMissing && GlobalPrefs::get().restoreMissingPresets())
    {
        lib.saveUser (currentPreset, {}, presetValues, presetEq, false);
        presetMissing = false;
        currentKeyword = PresetLibrary::kUser;
    }
}

juce::AudioProcessorEditor* ConcertPHXProcessor::createEditor() { return new ConcertPHXEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ConcertPHXProcessor(); }
