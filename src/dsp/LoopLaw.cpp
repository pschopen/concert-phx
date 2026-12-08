// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "LoopLaw.h"

#include <algorithm>
#include <cmath>

namespace fx
{

#include "LossTable.inc"
#include "ShelfTable.inc"
#include "ApTable.inc"
#include "GainCorr.inc"
#include "LossScale.inc"

static float apTable (const float (*tab)[10][kApSizes][kApRts], int type, int seg, int sizeIdx, float rt)
{
    int i = 0;
    while (i < kApSizes - 2 && sizeIdx > kApSizeIdx[i + 1]) ++i;
    const float ts = std::clamp ((float) (sizeIdx - kApSizeIdx[i]) / (float) (kApSizeIdx[i + 1] - kApSizeIdx[i]), 0.0f, 1.0f);
    int j = 0;
    while (j < kApRts - 2 && rt > kApRtVal[j + 1]) ++j;
    const float tr = std::clamp ((rt - kApRtVal[j]) / (kApRtVal[j + 1] - kApRtVal[j]), 0.0f, 1.0f);
    auto at = [&] (int si, int ri) { return tab[type][seg][si][ri]; };
    const float lo = at (i, j) + tr * (at (i, j + 1) - at (i, j));
    const float hi = at (i + 1, j) + tr * (at (i + 1, j + 1) - at (i + 1, j));
    return lo + ts * (hi - lo);
}

static float gainCorr (int type, int sizeIdx, float rt)
{
    int i = 0;
    while (i < kGcSizes - 2 && sizeIdx > kGcSizeIdx[i + 1]) ++i;
    const float ts = std::clamp ((float) (sizeIdx - kGcSizeIdx[i]) / (float) (kGcSizeIdx[i + 1] - kGcSizeIdx[i]), 0.0f, 1.0f);
    int j = 0;
    while (j < kGcRts - 2 && rt > kGcRtVal[j + 1]) ++j;
    const float tr = std::clamp ((rt - kGcRtVal[j]) / (kGcRtVal[j + 1] - kGcRtVal[j]), 0.0f, 1.0f);
    auto at = [&] (int si, int ri) { return kGainCorr[type][si][ri]; };
    const float lo = at (i, j) + tr * (at (i, j + 1) - at (i, j));
    const float hi = at (i + 1, j) + tr * (at (i + 1, j + 1) - at (i + 1, j));
    return lo + ts * (hi - lo);
}

static float lossScale (int type, int sizeIdx, float rtSec)
{
    int i = 0;
    while (i < kLsSizes - 2 && sizeIdx > kLsSizeIdx[i + 1]) ++i;
    const float ts = std::clamp ((float) (sizeIdx - kLsSizeIdx[i]) / (float) (kLsSizeIdx[i + 1] - kLsSizeIdx[i]), 0.0f, 1.0f);
    // interpolate over 1/RT (the loss is linear in 1/RT)
    const float x = 1.0f / std::max (rtSec, 1e-3f);
    int j = 0;
    while (j < kLsRts - 2 && x < 1.0f / kLsRt[j + 1]) ++j;
    const float x0 = 1.0f / kLsRt[j], x1 = 1.0f / kLsRt[j + 1];
    const float tr = std::clamp ((x - x0) / (x1 - x0), 0.0f, 1.0f);
    auto at = [&] (int si, int ri) { return kLossScale[type][si][ri]; };
    const float lo = at (i, j) + tr * (at (i, j + 1) - at (i, j));
    const float hi = at (i + 1, j) + tr * (at (i + 1, j + 1) - at (i + 1, j));
    return lo + ts * (hi - lo);
}

static float interpLoss (const float (*tab)[9], int type, int sizeIdx)
{
    int k = 0;
    while (k < 7 && sizeIdx > kLossSizes[k + 1]) ++k;
    const float t = std::clamp ((float) (sizeIdx - kLossSizes[k]) / (float) (kLossSizes[k + 1] - kLossSizes[k]), 0.0f, 1.0f);
    return tab[type][k] + t * (tab[type][k + 1] - tab[type][k]);
}

// Calibration of the transitions
LoopCalibration gLoopCalibration = {
    /* rtRef */ { 54255.0f, 54255.0f, 54255.0f },
    /* fixedLoss (scale of A) */ 1.0f,
    /* apGain */ 0.05f,
    /* apFraction */ 0.406f,
    /* midShelfDepth (scale) */ 1.0f,
    /* lowShelfDepth (scale) */ 1.0f,
    /* dampGroupA */ { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    /* dampGroupB */ { 1, 1, 1, 1, 1, 1, 0.3933f, 0.1459f, 0.0005f, 0.0005f, 0 },
    /* dampGroupC */ { 0.9623f, 0.7258f, 0.2951f, 0.1238f, 0.0312f, 0, 0, 0, 0, 0, 0 },
    /* transMask */ 0x3ff,
    /* apDelayOverride */ {},
    /* apOverrideA */ -9.0f,
    /* apOverrideB */ -9.0f,
    /* transFromLine */ 0,
    /* transGainScale */ { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    /* apSegA */ { -9, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
    /* apSegB */ { -9, -9, -9, -9, -9, -9, -9, -9, -9, -9 },
};

// transitions by source segment: group A = {2,6}, B = {0,9}, C = rest
static int dampGroup (int seg)
{
    if (seg == 2 || seg == 6) return 0;
    if (seg == 0 || seg == 9) return 1;
    return 2;
}

LoopOutput computeLoop (const LoopInput& in)
{
    const auto& cal = gLoopCalibration;
    LoopOutput out;
    out.active = in.rtSeconds > 0.0f;

    // every transition gets the same gain: loss per pass (dB) = A + B / RT
    const float lossDb = (interpLoss (kLossA, in.type, in.sizeIdx) * cal.fixedLoss
                          + interpLoss (kLossB, in.type, in.sizeIdx) / std::max (1e-3f, in.rtSeconds))
                         * lossScale (in.type, in.sizeIdx, in.rtSeconds);
    const float g = out.active ? std::pow (10.0f, -lossDb / 20.0f) * gainCorr (in.type, in.sizeIdx, in.rtNorm) : 0.0f;
    for (int s = 0; s < model::kNumSegments; ++s)
        out.gain[s] = g;

    // segment allpass: measured length and coefficient (per type and segment)
    out.apGain = cal.apGain;
    for (int s = 0; s < model::kNumSegments; ++s)
    {
        out.apDelay48k[s] = cal.apDelayOverride[s];
        float a = in.segApGain[s], b = in.segApGain[s];
        if (out.active)
        {
            // measured feed-forward / feedback coefficients vs size and Reverb Time,
            // plus the segment's own offset at Reverb Time 0
            a = apTable (kApA, in.type, s, in.sizeIdx, in.rtNorm);
            b = apTable (kApB, in.type, s, in.sizeIdx, in.rtNorm);
        }
        out.segApGain[s] = cal.apSegA[s] > -5.0f ? cal.apSegA[s] : cal.apOverrideA > -5.0f ? cal.apOverrideA : a;
        out.segApFeedback[s] = cal.apSegB[s] > -5.0f ? cal.apSegB[s] : cal.apOverrideB > -5.0f ? cal.apOverrideB : b;
        out.gain[s] *= cal.transGainScale[s];
        if (! (cal.transMask & (1 << s)))
            out.gain[s] = 0.0f;
    }

    // Low-Mid Balance: fixed per-pass shelf at the crossover frequency
    const int L = std::clamp (in.lowMidStep, 0, 100);
    out.shelfHigh = (float) std::exp (-kMidShelf[L] * cal.midShelfDepth);
    out.shelfLow = (float) std::exp (-kLowShelf[L] * cal.lowShelfDepth);
    out.shelfPole = (float) std::exp (-2.0 * 3.14159265358979 * in.xoverHz / in.sampleRate);

    // Damping: one-pole lowpass whose cutoff moves from Damp Frequency towards Nyquist.
    // Group A (2->5, 6->3) is always damped at Damp Frequency; group B opens above
    // Damping Factor 5, group C below it (cutoff = Fc + w * (fs/2 - Fc)).
    static const float kWB[11] = { 0, 0, 0, 0, 0, 0, 0.15f, 0.25f, 0.40f, 0.75f, -1 };
    static const float kWC[11] = { 0, 0.10f, 0.40f, 0.60f, 0.80f, -1, -1, -1, -1, -1, -1 };
    const double fc = std::min ((double) in.dampHz * cal.dampFcScale, in.sampleRate * 0.45);
    const int X = std::clamp (in.dampStep, 0, 10);
    for (int s = 0; s < model::kNumSegments; ++s)
    {
        const int grp = dampGroup (s);
        float w = grp == 0 ? 0.0f : grp == 1 ? kWB[X] : kWC[X];
        if (grp == 1 && cal.dampWB > -5.0f) w = cal.dampWB;
        if (grp == 2 && cal.dampWC > -5.0f) w = cal.dampWC;
        if (w < 0.0f)
        {
            out.dampPole[s] = 0.0f; // undamped
            continue;
        }
        const double top = cal.dampTop > 0.0f ? (double) cal.dampTop : 0.5 * in.sampleRate;
        const double f = std::min (fc + w * (top - fc), in.sampleRate * 0.45);
        out.dampPole[s] = (float) std::exp (-2.0 * 3.14159265358979 * f / in.sampleRate);
    }
    return out;
}

} // namespace fx
