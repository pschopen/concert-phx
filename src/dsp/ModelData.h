// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once
// Measured structural data of the reverb (all delays in samples at 48 kHz).
// Generated tables live in ModelData.cpp.

#include <cstdint>

namespace fx::model
{

constexpr int kNumTypes = 3;   // Plate, Chamber, Hall
constexpr int kNumSizes = 39;  // 4.0 .. 40.0 metres
constexpr int kNumSegments = 10;
constexpr int kNumEntries = 7; // envelope taps per input side
constexpr int kNumErSame = 8;  // ER taps to the same side
constexpr int kNumErCross = 5; // ER taps to the opposite side

struct TankTap
{
    int32_t delay; // samples after segment input
    int32_t channel; // 0 = left output, 1 = right output
    float gain;
    int32_t source;  // 0 = segment input line, 1 = allpass output, 2 = allpass internal line
};

struct SizeModel
{
    int32_t diffM[2][4];       // [input side][allpass] lengths (unused entries 0)
    int32_t segTapOffset[kNumSegments];
    int32_t segTapCount[kNumSegments];
    int32_t entryExtra[2][kNumEntries]; // added injection delay per entry
    int32_t transDelay[kNumSegments];   // input->input delay of segment s -> next(s)
    int32_t apLength[kNumSegments];     // segment allpass length
};

struct TypeModel
{
    int32_t diffPreDelay;  // 0 / 33 / 66
    int32_t diffNumAp;     // 4 (plate), 3 (chamber), 2 (hall)
    float diffGainMax;     // allpass coefficient at 100 % diffusion
    float segApGain[kNumSegments]; // segment allpass coefficient (Reverb Time 0)
    const SizeModel* sizes; // kNumSizes entries
    const TankTap* taps;    // pool referenced by segTapOffset
};

const TypeModel& typeModel (int type);
// natively measured structure for a sample rate (delays in samples at rate / multiple,
// same tap order as the 48 kHz model) or nullptr when only the 48 kHz model applies
const TypeModel* typeModelAtRate (int type, double sampleRate, int& multiple);
// measured predelay offsets per step (samples relative to floor(label * fs / 1000)) or nullptr
const signed char* predelayOffsetsAtRate (double sampleRate);

// ring order: segment -> next segment
extern const int kNext[kNumSegments];
// sign of each transition (the ring contains one inversion)
extern const float kTransSign[kNumSegments];
// which segment each envelope entry feeds, per input side
extern const int kEntrySegment[2][kNumEntries];
// envelope entry time fractions (of Envelope Time), per input side
extern const double kEntryFrac[2][kNumEntries];
// envelope attack anchor tables (attack 0,25,50,75,100) and slope weights
extern const float kEnvAnchors[5][kNumEntries];
extern const float kEnvSlopeWeight[kNumEntries];

// early reflections: time fractions of Early Time
extern const double kErFracSame[2][kNumErSame];
extern const double kErFracCross[2][kNumErCross];
extern const int kErCrossExtra[2];             // extra delay of cross taps (L->R, R->L)
extern const float kErAnchors[5][kNumErSame + kNumErCross];
extern const float kErSlopeWeightSame[kNumErSame];
extern const float kErSlopeWeightCross[kNumErCross];
extern const float kErEnergy; // sum of squared ER gains
// predelay steps whose internal value lies just below the label (truncated one sample shorter)
extern const unsigned char kPredelayShort[127];

} // namespace fx::model
