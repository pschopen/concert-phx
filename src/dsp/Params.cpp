// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "Params.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace fx
{

#include "ParamTables.inc"

static const ParamInfo kInfos[kNumDspParams] = {
    { "mix",         "Mix",            "Mix",      1.0f },
    { "diffusion",   "Diffusion",      "Diffuse",  0.66f },
    { "reverbType",  "Reverb Type",    "Type",     1.0f },
    { "diffSize",    "Diffuser Size",  "Diff Sz",  0.0f },
    { "predelay",    "Predelay",       "Pre-Dly",  0.18254f },
    { "earlyAttack", "Early Attack",   "ER Att",   0.44f },
    { "earlyTime",   "Early Time",     "ER Time",  0.515873f },
    { "earlySlope",  "Early Slope",    "ER Slope", 0.76378f },
    { "envAttack",   "Attack",         "Atk",      0.46f },
    { "envTime",     "Attack Time",    "Atk Time", 0.634921f },
    { "envSlope",    "Attack Slope",   "AtkSlope", 0.653543f },
    { "reverbSize",  "Size",           "Size",     0.842105f },
    { "reverbTime",  "Reverb Time",    "Rev Time", 0.4039f },
    { "xoverFreq",   "Crossover",      "Xover",    0.429907f },
    { "lowMidBal",   "Low-Mid",        "Low-Mid",  0.38f },
    { "dampFreq",    "Damp Freq",      "DampFreq", 0.724409f },
    { "dampFactor",  "Damping",        "Damping",  0.5f },
    { "earlyLevel",  "Early Level",    "Early",    0.892473f },
    { "reverbLevel", "Reverb Level",   "Reverb",   0.956989f },
    { "width",       "Width",          "Width",    0.5f },
    { "filterType",  "Cut Filter Type", "Cut Type", 0.0f },
    { "outFreq",     "Out Freq",       "Out Freq", 0.732283f },
};

const ParamInfo& paramInfo (int index) { return kInfos[std::clamp (index, 0, kNumDspParams - 1)]; }

int numSteps (int param) { return kStepTables[param].numSteps; }

int stepIndex (int param, float v)
{
    const auto& t = kStepTables[param];
    v = std::clamp (v, 0.0f, 1.0f);
    // last step whose lower bound is <= v (tables come from 1/20000 sampling;
    // allow half a sampling interval so exact k/(N-1) values land correctly)
    const float* end = t.lo + t.numSteps;
    const float* it = std::upper_bound (t.lo, end, v + 0.00005f);
    int idx = (int) (it - t.lo) - 1;
    return std::clamp (idx, 0, t.numSteps - 1);
}

float stepValue (int param, float v)
{
    if (param == kMix)
        return std::clamp (v, 0.0f, 1.0f) * 100.0f; // continuous
    return kStepTables[param].value[stepIndex (param, v)];
}

namespace
{
std::string fmt (const char* f, double x)
{
    char buf[48];
    std::snprintf (buf, sizeof (buf), f, x);
    return buf;
}

std::string hz (double f)
{
    if (f >= 1000.0)
        return fmt (f >= 10000.0 ? "%.1f kHz" : "%.2f kHz", f / 1000.0);
    return fmt ("%.0f Hz", f);
}

std::string lower (const std::string& in)
{
    std::string out;
    for (char c : in)
        out += (char) std::tolower ((unsigned char) c);
    return out;
}

const char* const kTypeNames[] = { "Plate", "Chamber", "Hall" };
const char* const kWidthNames[] = { "Narrow", "Less", "Normal", "More", "Wide" };
const char* const kFilterNames[] = { "Low-pass 6", "Low-pass 12", "High-pass 6", "High-pass 12" };
} // namespace

std::string displayText (int param, float v)
{
    const int s = stepIndex (param, v);
    const double x = stepValue (param, v);
    switch (param)
    {
        case kMix:
        {
            const int pct = (int) std::lround (std::clamp (v, 0.0f, 1.0f) * 100.0f);
            return pct <= 0 ? "Dry" : pct >= 100 ? "Wet" : std::to_string (pct) + " %";
        }
        case kDiffusion:     return fmt ("%.0f %%", x);
        case kReverbType:    return kTypeNames[std::clamp (s, 0, 2)];
        case kDiffuserSize:  return s == 0 ? "Linked" : fmt ("x%.2f", x);
        case kPredelay:
        case kEarlyTime:
        case kEnvTime:       return fmt ("%.0f ms", x);
        case kEarlyAttack:
        case kEnvAttack:     return fmt ("%.0f", x);
        case kEarlySlope:
        case kEnvSlope:
        case kXoverFreq:
        case kDampFreq:
        case kOutFreq:       return hz (x);
        case kReverbSize:    return fmt (x < 10.0 && x != std::floor (x) ? "%.1f m" : "%.0f m", x);
        case kReverbTime:
        {
            if (x <= 0.0) return "0 s (no tail)";
            return fmt (x < 10.0 ? "%.2f s" : x < 100.0 ? "%.1f s" : "%.0f s", x);
        }
        case kLowMidBalance:
        {
            const int d = (int) std::lround (x) - 50;
            return d == 0 ? "Even" : d < 0 ? "Low +" + std::to_string (-d) : "Mid +" + std::to_string (d);
        }
        case kDampFactor:    return s == 0 ? "0 (dark)" : s >= 10 ? "10 (bright)" : std::to_string (s);
        case kEarlyLevel:
        case kReverbLevel:   return x < -900.0 ? "Off" : fmt ("%.1f dB", x);
        case kWidth:         return kWidthNames[std::clamp (s, 0, 4)];
        case kFilterType:    return kFilterNames[std::clamp (s, 0, 3)];
        default:             return fmt ("%g", x);
    }
}

float normalisedForStep (int param, int step)
{
    const auto& t = kStepTables[param];
    step = std::clamp (step, 0, t.numSteps - 1);
    const float lo = t.lo[step];
    const float hi = step + 1 < t.numSteps ? t.lo[step + 1] : 1.0f;
    if (t.numSteps > 1)
    {
        const float exact = (float) step / (float) (t.numSteps - 1);
        if (exact >= lo - 0.00003f && (exact < hi || step == t.numSteps - 1))
            return exact;
    }
    return step == t.numSteps - 1 ? 1.0f : 0.5f * (lo + hi);
}

float normalisedFromText (int param, const std::string& textIn)
{
    const std::string text = lower (textIn);
    const auto& t = kStepTables[param];

    // named steps: the display text of a step, or (for the switches) a word in it
    for (int i = 0; i < t.numSteps; ++i)
        if (lower (displayText (param, normalisedForStep (param, i))) == text)
            return normalisedForStep (param, i);
    auto pick = [&] (const char* const* names, int n) -> float
    {
        for (int i = 0; i < n; ++i)
            if (text.find (lower (names[i])) != std::string::npos)
                return normalisedForStep (param, i);
        return -1.0f;
    };
    if (param == kReverbType) return pick (kTypeNames, 3);
    if (param == kWidth) return pick (kWidthNames, 5);
    if (param == kFilterType)
    {
        const bool high = text.find ("high") != std::string::npos || text.find ("hp") != std::string::npos;
        const bool steep = text.find ("12") != std::string::npos;
        return normalisedForStep (param, (high ? 2 : 0) + (steep ? 1 : 0));
    }
    if (param == kMix)
    {
        if (text.find ("dry") != std::string::npos) return 0.0f;
        if (text.find ("wet") != std::string::npos) return 1.0f;
    }
    if ((param == kEarlyLevel || param == kReverbLevel) && text.find ("off") != std::string::npos)
        return 0.0f;
    if (param == kDiffuserSize && text.find ("link") != std::string::npos)
        return 0.0f;
    if (param == kLowMidBalance && text.find ("even") != std::string::npos)
        return normalisedForStep (param, 50);

    // numbers (an "x" before a diffuser factor is allowed)
    std::string num = text;
    while (! num.empty() && (num[0] == 'x' || num[0] == ' ' || num[0] == '+'))
        num.erase (0, 1);
    const auto firstDigit = num.find_first_of ("-0123456789.");
    if (param == kLowMidBalance && firstDigit != std::string::npos)
        num = num.substr (firstDigit);
    char* endp = nullptr;
    double x = std::strtod (num.c_str(), &endp);
    if (endp == num.c_str())
        return -1.0f; // not parseable
    if (param == kLowMidBalance)
    {
        if (text.find ("low") != std::string::npos) x = 50.0 - std::fabs (x);
        else if (text.find ("mid") != std::string::npos) x = 50.0 + std::fabs (x);
    }
    // unit suffixes
    if (text.find ("khz") != std::string::npos || (text.find ('k') != std::string::npos && param != kReverbSize))
        x *= 1000.0;
    if ((param == kPredelay || param == kEarlyTime || param == kEnvTime) && text.find ("ms") == std::string::npos
        && text.find ('s') != std::string::npos)
        x *= 1000.0;

    if (param == kMix)
        return (float) std::clamp (x / 100.0, 0.0, 1.0);
    if (param == kReverbTime)
    {
        int best = 0;
        double bestErr = 1e30;
        for (int i = 0; i < t.numSteps; ++i)
        {
            const double e = std::fabs (std::log ((t.value[i] + 1e-3) / (x + 1e-3)));
            if (e < bestErr) { bestErr = e; best = i; }
        }
        return normalisedForStep (param, best);
    }
    int best = 0;
    double bestErr = 1e30;
    for (int i = 0; i < t.numSteps; ++i)
    {
        const double e = std::fabs (t.value[i] - x);
        if (e < bestErr) { bestErr = e; best = i; }
    }
    return normalisedForStep (param, best);
}


// continuous Reverb Time (the display rounds to three significant digits)
#include "RtCurve.inc"
float reverbTimeExact (float normalised)
{
    if (stepValue (kReverbTime, normalised) <= 0.0f)
        return 0.0f;
    const float p = std::clamp (normalised, 0.0f, 1.0f);
    int lo = 0, hi = kRtCurveN - 1;
    while (hi - lo > 1) { const int m = (lo + hi) / 2; (kRtCurveP[m] <= p ? lo : hi) = m; }
    const float t = (p - kRtCurveP[lo]) / std::max (1e-9f, kRtCurveP[hi] - kRtCurveP[lo]);
    if (kRtCurveS[lo] <= 0.0f)
        return kRtCurveS[hi];
    return kRtCurveS[lo] * std::pow (kRtCurveS[hi] / kRtCurveS[lo], std::clamp (t, 0.0f, 1.0f));
}
} // namespace fx
