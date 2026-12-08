// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once
// Parameter definitions. All parameters are normalised 0..1 and quantised into
// steps (src/dsp/ParamTables.inc); the display texts are Concert-PHX's own.

#include <string>

namespace fx
{

enum ParamId
{
    kMix = 0,
    kDiffusion,
    kReverbType,
    kDiffuserSize,
    kPredelay,
    kEarlyAttack,
    kEarlyTime,
    kEarlySlope,
    kEnvAttack,
    kEnvTime,
    kEnvSlope,
    kReverbSize,
    kReverbTime,
    kXoverFreq,
    kLowMidBalance,
    kDampFreq,
    kDampFactor,
    kEarlyLevel,
    kReverbLevel,
    kWidth,
    kFilterType,
    kOutFreq,
    kNumDspParams // 22 (the step tables have a 23rd entry, zoom, which is a GUI state here)
};

struct ParamInfo
{
    const char* id;        // stable automation id
    const char* name;      // full name (host automation lists)
    const char* shortName; // up to 8 characters for small host displays
    float defaultValue;    // normalised default (= factory preset "Concert Hall")
};

const ParamInfo& paramInfo (int index);

struct StepTable
{
    int numSteps;
    const float* lo;          // normalised lower bound of each step
    const float* value;       // numeric value of each step (ms, Hz, dB, ...)
};

// Step index for a normalised value
int stepIndex (int param, float normalised);
int numSteps (int param);
// Numeric value (ms / Hz / dB / metres / seconds ...) for a normalised value
float stepValue (int param, float normalised);
float reverbTimeExact (float normalised); // continuous internal Reverb Time in seconds
// Decay you actually hear (mid-frequency T20 of the tail, seconds) for Reverb Type, Size and Reverb Time:
// larger rooms ring longer than the Reverb Time setting, smaller ones shorter. 0 without a tail,
// -1 beyond the measured range (Reverb Time above 20 s). Measured table: tools/gen_decaytable.py.
float heardDecaySeconds (float typeNorm, float sizeNorm, float reverbTimeNorm);
// Display text, e.g. "32 m", "-3.0 dB", "2.21 s", "4.5 kHz"
std::string displayText (int param, float normalised);
// Normalised value of the centre of a step
float normalisedForStep (int param, int step);
// Parse a typed-in value ("2.5 s", "440", "-3 dB") into the closest normalised value
float normalisedFromText (int param, const std::string& text);

} // namespace fx
