// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "Params.h"

#include <algorithm>
#include <cmath>

namespace fx
{

#include "DecayTable.inc"

float heardDecaySeconds (float typeNorm, float sizeNorm, float reverbTimeNorm)
{
    const float rt = stepValue (kReverbTime, reverbTimeNorm);
    if (rt <= 0.0f)
        return 0.0f;
    if (rt > kDecayRt[kDecayRts - 1] * 1.001f)
        return -1.0f;
    const int type = std::clamp (stepIndex (kReverbType, typeNorm), 0, 2);
    const int size = std::clamp (stepIndex (kReverbSize, sizeNorm), 0, (int) (sizeof (kDecayRatio[0]) / sizeof (kDecayRatio[0][0])) - 1);
    const float* row = kDecayRatio[type][size];
    // interpolate over log(Reverb Time), constant outside the measured points
    float ratio = rt <= kDecayRt[0] ? row[0] : row[kDecayRts - 1];
    for (int j = 0; j + 1 < kDecayRts; ++j)
        if (rt >= kDecayRt[j] && rt <= kDecayRt[j + 1])
        {
            const float t = std::log (rt / kDecayRt[j]) / std::log (kDecayRt[j + 1] / kDecayRt[j]);
            ratio = row[j] + t * (row[j + 1] - row[j]);
            break;
        }
    return rt * ratio;
}

} // namespace fx
