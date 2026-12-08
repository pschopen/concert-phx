// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once

#include "PresetLibrary.h"
#include "dsp/Engine.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

class ConcertPHXProcessor : public juce::AudioProcessor
{
public:
    ConcertPHXProcessor();
    ~ConcertPHXProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Concert-PHX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return currentPreset; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- presets
    void loadPreset (const PresetLibrary::Preset& p, const juce::String& keyword);
    void reloadPreset();
    void setComparing (bool on);
    bool isComparing() const { return comparing; }
    bool isModified() const;
    std::array<float, fx::kNumDspParams> currentValues() const;
    void setValue (int id, float normalised);
    void matchPresetFromParameters(); // "display preset" from automation

    juce::String currentPreset { "Concert Hall" };
    juce::String currentKeyword { "Essentials" };
    bool presetMissing = false;
    std::array<float, fx::kNumDspParams> presetValues {};
    std::array<float, fx::kNumDspParams> editedValues {}; // kept while comparing
    fx::EqSettings presetEq, editedEq;                       // the same for the EQ

    // ---- GUI state
    int subpage = 3; // 0 = Attack, 1 = Tail, 2 = Early, 3 = EQ (opens on the EQ)
    float uiScale = 1.0f; // editor size relative to 740 x 430 (freely resizable)
    bool spectrumOn = false;

    // ---- metering / analysis (written by audio thread)
    std::atomic<float> inPeak[2] {}, outPeak[2] {};
    std::atomic<bool> suspended { false };
    juce::AbstractFifo specFifo { 8192 };
    std::vector<float> specBuffer = std::vector<float> (8192);

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- 5-band EQ of the reverb signal; together with the output filter it is one EQ, stored in presets
    static juce::String eqId (int band, const char* what) { return PresetLibrary::eqId (band, what); } // Freq / Gain / Q
    static constexpr const char* kEqOnId = PresetLibrary::kEqOnId;
    static constexpr float kEqMaxGain = 15.0f;
    fx::EqSettings currentEq() const;
    void applyEq (const fx::EqSettings&);
    static juce::StringArray eqParamIds();

private:
    fx::Engine engine;
    std::array<std::atomic<float>*, fx::kNumDspParams> raw {};
    std::atomic<float>* eqOnRaw = nullptr;
    std::array<std::atomic<float>*, fx::kEqBands> eqFreqRaw {}, eqGainRaw {}, eqQRaw {};
    bool comparing = false;
    int quietSamples = 0;
    juce::int64 lastHostPos = -1;
    juce::AudioBuffer<float> work;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConcertPHXProcessor)
};
