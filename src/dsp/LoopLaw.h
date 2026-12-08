// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once
// Per-pass behaviour of the ring transitions (decay, crossover shelf, damping,
// allpass). Kept separate so the calibration lives in one place.

#include "ModelData.h"

namespace fx
{

struct LoopInput
{
    int type = 2;
    int sizeIdx = 30;
    float metres = 32.0f;
    float rtSeconds = 2.0f;
    float rtNorm = 0.5f;   // normalised Reverb Time parameter
    float xoverHz = 440.0f;
    int lowMidStep = 36;   // 0..100
    float dampHz = 4000.0f;
    int dampStep = 5;      // 0..10
    double sampleRate = 48000.0;
    int transDelay48k[model::kNumSegments] {};
    float segApGain[model::kNumSegments] {};
};

struct LoopOutput
{
    bool active = true;
    float gain[model::kNumSegments] {};
    float apGain = 0.05f;
    int apDelay48k[model::kNumSegments] {}; // 0 = use the measured length
    float segApGain[model::kNumSegments] {};
    float segApFeedback[model::kNumSegments] {};
    float shelfLow = 1.0f, shelfHigh = 1.0f, shelfPole = 0.0f;
    float dampPole[model::kNumSegments] {};
};

LoopOutput computeLoop (const LoopInput& in);

// calibration constants
struct LoopCalibration
{
    float rtRef[model::kNumTypes];  // ring length at which Reverb Time is literal
    float fixedLoss;                // constant per-pass loss (nepers)
    float apGain;
    float apFraction;               // allpass length as fraction of the shortest transition
    float midShelfDepth;            // nepers at Low-Mid Balance 0
    float lowShelfDepth;            // nepers at Low-Mid Balance 100
    float dampGroupA[11];           // pole scale per damping step, three transition groups
    float dampGroupB[11];
    float dampGroupC[11];
    // calibration hooks (not used in normal operation)
    int transMask = 0x3ff;
    int apDelayOverride[model::kNumSegments] {};
    float apOverrideA = -9.0f, apOverrideB = -9.0f; // > -5: override all segment allpasses
    int transFromLine = 0;
    float transGainScale[model::kNumSegments] { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }; // calibration: transitions read the allpass internal line
    float apSegA[model::kNumSegments] { -9, -9, -9, -9, -9, -9, -9, -9, -9, -9 };
    float apSegB[model::kNumSegments] { -9, -9, -9, -9, -9, -9, -9, -9, -9, -9 };
    float dampWB = -9.0f, dampWC = -9.0f; // > -5: override the group B / C cutoff weight
    float dampFcScale = 1.0f;             // scale of the damping frequency
    float dampTop = 0.0f;                 // upper cutoff (Hz); <= 0: fs / 2
};

extern LoopCalibration gLoopCalibration;

} // namespace fx
