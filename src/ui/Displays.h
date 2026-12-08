// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once

#include "Theme.h"
#include "dsp/Engine.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

class ConcertPHXProcessor;

namespace ui
{

// Input / output level meters: four rounded bars (in L/R, out L/R)
class LevelMeters : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit LevelMeters (ConcertPHXProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    ConcertPHXProcessor& proc;
    float meters[4] { -60.0f, -60.0f, -60.0f, -60.0f }, peaks[4] { -60.0f, -60.0f, -60.0f, -60.0f };
    int peakHold[4] {};
};

// Output-filter curve, live spectrum (click to toggle), threshold button,
// 5-band EQ of the reverb signal with draggable points
class MeterArea : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit MeterArea (ConcertPHXProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverBand = -1; }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    float eqValue (int band, const char* what) const;
    void setEqValue (int band, const char* what, float plainValue);
    juce::RangedAudioParameter* eqParam (int band, const char* what) const;
    juce::Point<float> nodePosition (int band, juce::Rectangle<float> plot) const;
    int bandAt (juce::Point<float> p) const;
    float yForGain (float db, juce::Rectangle<float> r) const;
    float gainForY (float y, juce::Rectangle<float> r) const;
    float freqForX (float x, juce::Rectangle<float> r) const;
    bool eqEnabled() const;
    void switchEqOn();
    static constexpr int kFilterNode = fx::kEqBands; // the output filter's point, after the EQ points
    juce::RangedAudioParameter* outFreqParam() const;
    double eqTotalDb (double freq) const; // sum of the EQ bands (0 while the EQ is off)
    juce::TextButton eqButton { "EQ" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqAttachment;
    int hoverBand = -1, dragBand = -1;

    void timerCallback() override;
    juce::Rectangle<float> plotArea() const;
    float xForFreq (float f, juce::Rectangle<float> r) const;
    float filterMagDb (double f) const;

    ConcertPHXProcessor& proc;
    juce::TextButton threshold { "T" };
    juce::dsp::FFT fft { 11 };
    std::vector<float> fftData = std::vector<float> (4096, 0.0f);
    std::vector<float> spectrum = std::vector<float> (1024, -120.0f);
    std::vector<float> ring = std::vector<float> (2048, 0.0f);
    int ringPos = 0;
};

// Tail page: where the crossover and the damping act and which way Low-Mid and Damping tilt the tail
// (a sketch of the controls, not a measurement), with the mid-frequency decay you hear
class DecayBalanceDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DecayBalanceDisplay (juce::AudioProcessorValueTreeState& s) : state (s) {}
    void paint (juce::Graphics&) override;
    void refresh() { repaint(); }

private:
    float raw (int id) const;
    juce::AudioProcessorValueTreeState& state;
};

// Bars showing the envelope (reverb attack) or the early reflection taps on a fixed time axis
// (0 - 250 ms, the range of the Time control), so a change of Time visibly stretches or squeezes
// the pattern; the change is animated
class TapDisplay : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    enum Kind { envelope, early };
    TapDisplay (juce::AudioProcessorValueTreeState& s, Kind k);
    void paint (juce::Graphics&) override;
    void refresh();

private:
    void timerCallback() override;
    float targetMs() const;
    juce::AudioProcessorValueTreeState& state;
    Kind kind;
    float shownMs = -1.0f; // the length drawn, easing towards the Time setting
};

} // namespace ui
