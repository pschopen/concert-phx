// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#include "Engine.h"
#include "LoopLaw.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fx
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr float kSilenceThreshold = 1.7782794e-5f; // -95 dBFS

int nextPow2 (int n)
{
    int p = 1;
    while (p < n)
        p <<= 1;
    return p;
}

float onePoleCoef (double hz, double sr)
{
    return (float) std::exp (-2.0 * kPi * hz / sr);
}

// slope filter frequency of a tap with weight c (0 = 20 kHz, 1 = slope)
double slopeFreq (double slopeHz, double c)
{
    return 20000.0 - c * (20000.0 - slopeHz);
}

// interpolate one of the 5 anchor tables (attack 0, 25, 50, 75, 100)
template <size_t N>
void anchorGains (const float (*anchors)[N], int attackStep, float* out)
{
    const int seg = std::min (attackStep / 25, 3);
    const float t = (float) (attackStep - seg * 25) / 25.0f;
    for (size_t i = 0; i < N; ++i)
        out[i] = anchors[seg][i] + t * (anchors[seg + 1][i] - anchors[seg][i]);
}
} // namespace

// ---------------------------------------------------------------------------
void DelayLine::allocate (int maxDelay)
{
    const int n = nextPow2 (std::max (maxDelay + 2, 4));
    buf.assign ((size_t) n, 0.0f);
    mask = n - 1;
    pos = 0;
}

void DelayLine::clear() { std::fill (buf.begin(), buf.end(), 0.0f); }

// ---------------------------------------------------------------------------
Engine::Engine()
{
    for (int i = 0; i < kNumDspParams; ++i)
        params[(size_t) i] = paramInfo (i).defaultValue;
    segInput.assign (model::kNumSegments, 0.0f);
}

// Structural delays: the tank runs at the base rate (44.1 / 48 kHz)
// and multiplies all delays by the rate factor above that (88.2/96 -> x2 ...).
int Engine::scaleDelay (int samples48k) const
{
    return rateFactor * (int) std::lround (samples48k * baseRate / 48000.0);
}

// diffuser allpasses: a fixed 32-sample part plus a size-dependent part
int Engine::scaleDiffuser (int samples48k) const
{
    return rateFactor * (32 + (int) std::lround ((samples48k - 32) * baseRate / 48000.0));
}

void Engine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    eqDirty = true;
    srScale = sr / 48000.0;
    rateFactor = sr < 60000.0 ? 1 : sr < 120000.0 ? 2 : sr < 240000.0 ? 4 : 8;
    baseRate = sr / rateFactor;
    latency = 32 * rateFactor;
    allocateBuffers();
    dirty = true;
    updateInternals();
    reset();
}

void Engine::allocateBuffers()
{
    // generous maxima (48 kHz values scaled)
    const int maxPre = latency + (int) std::ceil (1.0 * sr) + 8 * 200;
    for (auto& l : inLine)
        l.allocate (maxPre);
    for (auto& l : wetLine)
        l.allocate (maxPre);
    for (auto& side : diffAp)
        for (auto& ap : side)
            ap.line.allocate (scaleDelay (2000));
    for (auto& d : diffOut)
        d.allocate (12000 + 8 * 600);
    for (auto& s : segLine)
        s.allocate (scaleDelay (40000));
    for (auto& s : apLine)
        s.allocate (scaleDelay (40000));
    for (auto& ap : transAp)
        ap.line.allocate (scaleDelay (40000));
}

void TankModulator::reset (double sampleRate, uint32_t seed, double startOffsetSeconds, double firstCorner)
{
    sr = sampleRate;
    rng = seed != 0 ? seed : 0x9e3779b9u;
    halfIndex = 0;
    // first ramp: +1 held until 0.105 s, then falling to -1 at firstCorner (about 1.38 s)
    const double t0 = 0.105, t1 = firstCorner;
    m = 1.0f;
    holdSamples = (int64_t) std::llround (t0 * sr);
    remaining = (int64_t) std::llround ((t1 - t0) * sr);
    slope = (float) (-2.0 / ((t1 - t0) * sr));
    // advance to the requested start time (e.g. a settle time of offline renders)
    for (int64_t k = (int64_t) std::llround (startOffsetSeconds * sr); k > 0; --k)
        next();
}

void TankModulator::startHalf (int direction)
{
    double secs;
    if (halfIndex < fixedHalf.size())
        secs = fixedHalf[halfIndex];
    else
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        secs = 1.0 + 0.3 * (double) (rng >> 8) / (double) (1u << 24);
    }
    ++halfIndex;
    remaining = std::max<int64_t> (1, (int64_t) std::llround (secs * sr));
    slope = (float) (direction * 2.0 / (double) remaining);
}

void Engine::reset()
{
    if (dirty && ! segInput.empty())
        updateInternals(); // gate times depend on the parameters
    // first corner of the modulation triangle: the first falling ramp is an ordinary random half
    // period (1.0 + 0.3 u s) after the 0.105 s hold, i.e. 1.105 - 1.405 s after processing start
    // Without a seed the mean is used.
    double corner = modFirstCorner;
    if (corner <= 0.0)
    {
        if (modSeed != 0)
        {
            uint32_t r = modSeed * 2654435761u + 0x6d2b79f5u;
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            corner = 0.105 + 1.0 + 0.3 * (double) (r >> 8) / (double) (1u << 24);
        }
        else
            corner = 1.255;
    }
    modulator.reset (sr, modSeed, modOffset, corner);
    gate.fs = sr;
    gate.blockLen = latency;
    gate.start();
    // advance the gate through the (silent) start offset of offline renders
    for (int64_t k = (int64_t) std::llround (modOffset * sr); k > 0; --k)
        gate.process (0.0f);
    dcX1[0] = dcX1[1] = dcY1[0] = dcY1[1] = 0.0f;
    for (auto& l : inLine) l.clear();
    for (auto& l : wetLine) l.clear();
    dcEnv[0] = dcEnv[1] = 0.0f;
    dcActive[0] = dcActive[1] = false;
    blockPos = 0;
    for (auto& side : diffAp)
        for (auto& ap : side) ap.line.clear();
    for (auto& d : diffOut) d.clear();
    for (auto& s : segLine) s.clear();
    for (auto& s : apLine) s.clear();
    for (auto& ap : transAp) ap.line.clear();
    for (auto& f : transShelf) f.z = 0;
    for (auto& f : transDamp) f.z = 0;
    for (auto& t : er) t.lp.z = 0;
    for (auto& e : entries) e.lp.z = 0;
    for (auto& f : outFilter) f.reset();
    for (auto& ch : eqFilter)
        for (auto& f : ch) f.reset();
}

void Engine::setParameter (int id, float v)
{
    if (id < 0 || id >= kNumDspParams)
        return;
    v = std::clamp (v, 0.0f, 1.0f);
    if (params[(size_t) id] != v)
    {
        params[(size_t) id] = v;
        dirty = true;
    }
}

// ---------------------------------------------------------------------------
void Engine::updateInternals()
{
    if (! dirty)
        return;
    dirty = false;

    auto P = [this] (int id) { return params[(size_t) id]; };
    const int type = stepIndex (kReverbType, P (kReverbType));
    {
        // relative modulation depth of the segment allpass coefficients (measured)
        static const float kModDepth[3] = { 0.0294f, 0.078f, 0.149f };
        modDepth = modOn ? kModDepth[std::clamp (type, 0, 2)] : 0.0f;
        modType = type;
    }
    {
        // measured corner of the wet-input DC blocker: Plate 140 Hz, Chamber 85 Hz, Hall 10 Hz
        static const double kDcHz[3] = { 140.0, 85.0, 10.0 };
        const double fc = kDcHz[std::clamp (type, 0, 2)];
        dcR = (float) std::exp (-2.0 * kPi * fc / sr);
        // the wet input is scaled by the same coefficient: early reflections by
        // R(fs) / R_hall(48 kHz) (all rates), the ring entries relative to 48 kHz
        // where the tank gains were calibrated
        erInScale = (float) (dcR / std::exp (-2.0 * kPi * 10.0 / 48000.0));
        entryInScale = (float) (dcR / std::exp (-2.0 * kPi * fc / 48000.0));
    }
    const int sizeIdx = stepIndex (kReverbSize, P (kReverbSize));
    const int dsIdx = stepIndex (kDiffuserSize, P (kDiffuserSize));
    const auto& tm = model::typeModel (type);

    // ---- diffuser (size linked to Reverb Size, or 4 m x factor)
    int diffSizeIdx = sizeIdx;
    if (dsIdx > 0)
    {
        const float metres = 4.0f * stepValue (kDiffuserSize, P (kDiffuserSize));
        int best = 0;
        float bestErr = 1e9f;
        for (int i = 0; i < model::kNumSizes; ++i)
        {
            const float m = stepValue (kReverbSize, normalisedForStep (kReverbSize, i));
            if (std::fabs (m - metres) < bestErr) { bestErr = std::fabs (m - metres); best = i; }
        }
        diffSizeIdx = best;
    }
    // natively measured tables for this base rate (44.1 kHz) where they exist
    int rmMul = 1;
    const model::TypeModel* rm = model::typeModelAtRate (type, sr, rmMul);
    const auto nd = [&] (int d48, int dNative) { return rm != nullptr ? rmMul * dNative : scaleDelay (d48); };
    const auto& dsm = tm.sizes[diffSizeIdx];
    const auto& dsmN = rm != nullptr ? rm->sizes[diffSizeIdx] : dsm;
    const float diffusion = stepValue (kDiffusion, P (kDiffusion)) / 100.0f;
    diffNumAp = tm.diffNumAp;
    for (int s = 0; s < 2; ++s)
        for (int a = 0; a < 4; ++a)
        {
            diffAp[s][a].delay = std::max (1, rm != nullptr ? rmMul * std::max (1, dsmN.diffM[s][a])
                                                            : scaleDiffuser (std::max (1, dsm.diffM[s][a])));
            diffAp[s][a].g = tm.diffGainMax * diffusion;
        }
    diffPre = rm != nullptr ? rmMul * rm->diffPreDelay : rateFactor * tm.diffPreDelay - (rateFactor - 1);
    {
        const int step = stepIndex (kPredelay, P (kPredelay));
        if (const signed char* po = model::predelayOffsetsAtRate (sr))
            predelaySamples = (int) std::floor (stepValue (kPredelay, P (kPredelay)) * sr / 1000.0 + 1e-9)
                              + po[std::clamp (step, 0, 126)];
        else
        {
            const double ms = stepValue (kPredelay, P (kPredelay)) - (model::kPredelayShort[std::clamp (step, 0, 126)] ? 1e-4 : 0.0);
            predelaySamples = (int) std::floor (ms * sr / 1000.0);
        }
    }

    // ---- early reflections
    {
        // Early Time is converted at a fixed 48 kHz (all rates)
        const double T = stepValue (kEarlyTime, P (kEarlyTime)) * 48.0;
        const double slope = stepValue (kEarlySlope, P (kEarlySlope));
        float a[model::kNumErSame + model::kNumErCross];
        anchorGains (model::kErAnchors, stepIndex (kEarlyAttack, P (kEarlyAttack)), a);
        double sq = 0;
        for (float x : a) sq += (double) x * x;
        const float norm = (float) (std::sqrt (model::kErEnergy) / std::sqrt (std::max (sq, 1e-12)));
        int k = 0;
        for (int side = 0; side < 2; ++side)
        {
            for (int i = 0; i < model::kNumErSame; ++i)
            {
                auto& t = er[(size_t) k++];
                t.side = side; t.out = side;
                t.delay = (int) std::floor (model::kErFracSame[side][i] * T);
                t.gain = a[i] * norm * erInScale;
                t.lp.a = onePoleCoef (slopeFreq (slope, model::kErSlopeWeightSame[i]), sr);
            }
            for (int i = 0; i < model::kNumErCross; ++i)
            {
                auto& t = er[(size_t) k++];
                t.side = side; t.out = 1 - side;
                t.delay = (int) std::floor (model::kErFracCross[side][i] * T) + rateFactor * model::kErCrossExtra[side];
                t.gain = a[model::kNumErSame + i] * norm * erInScale;
                t.lp.a = onePoleCoef (slopeFreq (slope, model::kErSlopeWeightCross[i]), sr);
            }
        }
    }

    // ---- envelope entries into the ring
    const auto& sm = tm.sizes[sizeIdx];
    const auto& smN = rm != nullptr ? rm->sizes[sizeIdx] : sm;
    {
        const double T = stepValue (kEnvTime, P (kEnvTime)) * 48.0; // fixed 48 kHz conversion (all rates)
        const double slope = stepValue (kEnvSlope, P (kEnvSlope));
        float a[model::kNumEntries];
        anchorGains (model::kEnvAnchors, stepIndex (kEnvAttack, P (kEnvAttack)), a);
        double sq = 0;
        for (float x : a) sq += (double) x * x;
        const float norm = (float) (1.0 / std::sqrt (std::max (sq, 1e-12)));
        int k = 0;
        for (int side = 0; side < 2; ++side)
            for (int j = 0; j < model::kNumEntries; ++j)
            {
                auto& e = entries[(size_t) k++];
                e.side = side;
                e.seg = model::kEntrySegment[side][j];
                e.delay = (int) std::floor (model::kEntryFrac[side][j] * T) + nd (sm.entryExtra[side][j], smN.entryExtra[side][j]);
                e.delay = std::max (0, e.delay + entryShift[(size_t) (side * model::kNumEntries + j)]);
                e.gain = a[j] * norm * entryInScale;
                e.lp.a = onePoleCoef (slopeFreq (slope, model::kEnvSlopeWeight[j]), sr);
                if (! (entryMask & (1 << (side * model::kNumEntries + j))))
                    e.gain = 0.0f;
            }
    }

    // ---- ring segments
    for (int s = 0; s < model::kNumSegments; ++s)
    {
        auto& v = segTaps[s];
        v.clear();
        const model::TankTap* t = (rm != nullptr ? rm->taps : tm.taps) + smN.segTapOffset[s];
        for (int i = 0; i < smN.segTapCount[s]; ++i)
            v.push_back ({ std::max (0, nd (t[i].delay, t[i].delay)), (int) t[i].channel, t[i].gain, (int) t[i].source });
        for (size_t k = 0; k < v.size(); ++k)
            if (tapOnlySeg >= 0 && (tapOnlySeg != s || (int) k != tapOnlyIdx))
                v[k].gain = 0.0f;
        for (auto& tp : v)
        {
            if (tp.src == 0) tp.gain *= lineTapScale[(size_t) s];
            if (! (tapSegMask & (1 << s)) || ! (tapSrcMask & (1 << tp.src)))
                tp.gain = 0.0f;
        }
        for (const auto& ts : tapShifts)
            if (ts.seg == s && ts.tap >= 0 && ts.tap < (int) v.size())
                v[(size_t) ts.tap].delay = std::max (0, v[(size_t) ts.tap].delay + ts.d);
    }

    // ---- loop (transitions)
    LoopInput li;
    li.type = type;
    li.sizeIdx = sizeIdx;
    li.metres = stepValue (kReverbSize, P (kReverbSize));
    // the DSP uses the Reverb Time parameter rounded to 127 levels (the per-pass
    // gain is constant between (k + 0.5) / 126 and jumps there); the display stays continuous
    const float rtQ = rtQuant ? std::round (P (kReverbTime) * 126.0f) / 126.0f : P (kReverbTime);
    li.rtSeconds = rtExact ? reverbTimeExact (rtQ) : stepValue (kReverbTime, rtQ);
    li.rtNorm = rtQ;
    li.xoverHz = stepValue (kXoverFreq, P (kXoverFreq));
    li.lowMidStep = stepIndex (kLowMidBalance, P (kLowMidBalance));
    li.dampHz = stepValue (kDampFreq, P (kDampFreq));
    li.dampStep = stepIndex (kDampFactor, P (kDampFactor));
    li.sampleRate = sr;
    for (int s = 0; s < model::kNumSegments; ++s)
        li.segApGain[s] = tm.segApGain[s];
    for (int s = 0; s < model::kNumSegments; ++s)
        li.transDelay48k[s] = sm.transDelay[s];
    const LoopOutput lo = computeLoop (li);
    tailActive = lo.active;
    gate.fs = sr;
    gate.setTimes (li.rtSeconds, li.metres, li.rtNorm);
    for (int s = 0; s < model::kNumSegments; ++s)
    {
        auto& tr = trans[(size_t) s];
        tr.next = model::kNext[s];
        const int total = std::max (2, transOverride[(size_t) s] > 0 ? transOverride[(size_t) s]
                                                                     : nd (sm.transDelay[s], smN.transDelay[s]));
        const int apd = std::clamp (apOverride[(size_t) s] > 0 ? apOverride[(size_t) s]
                                    : lo.apDelay48k[s] > 0 ? scaleDelay (lo.apDelay48k[s]) : nd (sm.apLength[s], smN.apLength[s]),
                                    1, total - 1);
        transAp[s].delay = apd;
        transAp[s].g = lo.segApGain[s];
        transAp[s].gb = lo.segApFeedback[s];
        apBaseA[(size_t) s] = lo.segApGain[s];
        apBaseB[(size_t) s] = lo.segApFeedback[s];
        if (physAp)
        {
            static const float kGateIdle[3] = { 0.85f, 0.70f, 0.10f };
            gate.idle = kGateIdle[std::clamp (type, 0, 2)];
            static const float kApBase[3] = { -0.450f, 0.401f, 0.2801f };
            apBaseA[(size_t) s] = apBaseB[(size_t) s] = kApBase[std::clamp (type, 0, 2)];
            transAp[s].g = transAp[s].gb = apBaseA[(size_t) s];
        }
        modSign[(size_t) s] = s < 5 ? 1.0f : -1.0f;
        transAp[s].split = true;
        tr.fromLine = gLoopCalibration.transFromLine != 0;
        tr.readDelay = total - apd;
        tr.gain = lo.gain[s] * model::kTransSign[s];
        tr.shelfLow = lo.shelfLow;
        tr.shelfHigh = lo.shelfHigh;
        transShelf[s].a = lo.shelfPole;
        transDamp[s].a = lo.dampPole[s];
        tr.damped = lo.dampPole[s] > 0.0f;
    }

    // ---- output section
    auto dbToGain = [] (float db) { return db <= -999.0f ? 0.0f : std::pow (10.0f, db / 20.0f); };
    earlyGain = dbToGain (stepValue (kEarlyLevel, P (kEarlyLevel)));
    reverbGain = dbToGain (stepValue (kReverbLevel, P (kReverbLevel)));

    static const float widthDeg[5] = { 30.0f, 15.0f, 0.0f, -11.25f, -22.5f };
    const float wdeg = widthDeg[std::clamp (stepIndex (kWidth, P (kWidth)), 0, 4)];
    widthCos = std::cos (wdeg * (float) kPi / 180.0f);
    widthSin = std::sin (wdeg * (float) kPi / 180.0f);

    const float mix = std::clamp (P (kMix), 0.0f, 1.0f);
    if (evenPowerMix)
    {
        dryGain = std::cos (mix * (float) kPi * 0.5f);
        wetGain = std::sin (mix * (float) kPi * 0.5f);
    }
    else
    {
        dryGain = 1.0f - mix;
        wetGain = mix;
    }
    // 100 % wet keeps the float rounding leak cos(pi/2) = -4.37e-8 (-147 dB)

    filterType = stepIndex (kFilterType, P (kFilterType));
    const double fc = std::min ((double) stepValue (kOutFreq, P (kOutFreq)), sr * 0.49);
    for (auto& f : outFilter)
    {
        if (filterType == 0 || filterType == 2)
        {
            const double k = std::tan (kPi * fc / sr);
            const double a1 = (k - 1.0) / (k + 1.0);
            if (filterType == 0) { f.b0 = f.b1 = (float) (k / (1.0 + k)); }
            else { f.b0 = (float) (1.0 / (1.0 + k)); f.b1 = -f.b0; }
            f.b2 = 0; f.a1 = (float) a1; f.a2 = 0;
        }
        else
        {
            const double w = 2.0 * kPi * fc / sr, c = std::cos (w), s = std::sin (w);
            const double al = s / (2.0 * 0.70710678118654752);
            const double a0 = 1.0 + al;
            if (filterType == 1)
            {
                f.b0 = (float) ((1 - c) / 2 / a0); f.b1 = (float) ((1 - c) / a0); f.b2 = f.b0;
            }
            else
            {
                f.b0 = (float) ((1 + c) / 2 / a0); f.b1 = (float) (-(1 + c) / a0); f.b2 = f.b0;
            }
            f.a1 = (float) (-2 * c / a0); f.a2 = (float) ((1 - al) / a0);
        }
    }
}

// ---------------------------------------------------------------------------
void Engine::updateEq()
{
    eqDirty = false;
    eqActive = false;
    if (! eqOn)
        return;
    for (int b = 0; b < kEqBands; ++b)
    {
        if (std::abs (eqBands[(size_t) b].gainDb) > 0.01)
            eqActive = true;
        const auto k = eqCoeffs (eqBandType (b), eqBands[(size_t) b], sr);
        for (auto& ch : eqFilter)
        {
            ch[b].b0 = (float) k.b0; ch[b].b1 = (float) k.b1; ch[b].b2 = (float) k.b2;
            ch[b].a1 = (float) k.a1; ch[b].a2 = (float) k.a2;
        }
    }
}

void Engine::process (float* left, float* right, int n)
{
    updateInternals();
    if (eqDirty)
        updateEq();
    if (eqRestart)
    {
        // switched back on: start the filters from silence instead of old state
        eqRestart = false;
        for (auto& f : outFilter) f.reset();
        for (auto& ch : eqFilter)
            for (auto& f : ch) f.reset();
    }
    float* io[2] = { left, right };
    const int preRead = latency + predelaySamples + diffPre;

    for (int i = 0; i < n; ++i)
    {
        float diff[2];
        for (int c = 0; c < 2; ++c)
        {
            const float in = io[c][i];
            inLine[c].push (in);
            // wet-input DC blocker; skipped in blocks (32 samples x rate factor) judged
            // silent (bypass, the filter state follows the input)
            float w = in;
            if (inputHp)
            {
                if (dcActive[c] || hpAlways)
                {
                    w = in - dcX1[c] + dcR * dcY1[c];
                    dcX1[c] = in; dcY1[c] = w;
                }
                else
                {
                    dcX1[c] = in; dcY1[c] = in;
                }
                if (blockPos == latency - 1)
                {
                    dcEnv[c] = std::max (std::fabs (w), dcEnv[c] * 0.5f);
                    dcActive[c] = dcEnv[c] >= kSilenceThreshold;
                }
            }
            wetLine[c].push (w);
            float x = wetLine[c].read (preRead);
            for (int a = 0; a < diffNumAp; ++a)
                x = diffAp[c][a].process (x);
            diffOut[c].push (x);
            diff[c] = x;
        }
        (void) diff;
        blockPos = blockPos + 1 >= latency ? 0 : blockPos + 1;

        // early reflections
        float e[2] = { 0.0f, 0.0f };
        for (auto& t : er)
            e[t.out] += t.gain * t.lp.process (diffOut[t.side].read (t.delay));

        // tank modulation and level gate: allpass coefficients follow the shared triangle
        {
            const float mv = modulator.next();
            const float gv = gateOn ? gate.process (io[0][i] + io[1][i]) : 1.0f;
            if (modDepth > 0.0f || gateOn)
                for (int s = 0; s < model::kNumSegments; ++s)
                {
                    const float f = gv * (1.0f + modSign[(size_t) s] * modDepth * mv) / (1.0f + modSign[(size_t) s] * modDepth * modRef);
                    transAp[s].g = apBaseA[(size_t) s] * f;
                    transAp[s].gb = apBaseB[(size_t) s] * f;
                }
        }

        // ring: transitions read the past allpass output, entries add the present input
        for (auto& x : segInput) x = 0.0f;
        if (tailActive)
        {
            for (int s = 0; s < model::kNumSegments; ++s)
            {
                auto& tr = trans[(size_t) s];
                float x = tr.fromLine ? transAp[s].line.read (tr.readDelay + transAp[s].delay - 1) : apLine[s].read (tr.readDelay - 1);
                const float lo = transShelf[s].process (x);
                x = tr.shelfHigh * x + (tr.shelfLow - tr.shelfHigh) * lo;
                if (tr.damped)
                    x = transDamp[s].process (x);
                segInput[(size_t) tr.next] += tr.gain * x;
            }
        }
        for (auto& en : entries)
            segInput[(size_t) en.seg] += en.gain * en.lp.process (diffOut[en.side].read (en.delay));
        for (int s = 0; s < model::kNumSegments; ++s)
        {
            segLine[s].push (segInput[(size_t) s]);
            apLine[s].push (transAp[s].process (segInput[(size_t) s]));
        }

        float t[2] = { 0.0f, 0.0f };
        for (int s = 0; s < model::kNumSegments; ++s)
            for (const auto& tap : segTaps[s])
                t[tap.ch] += tap.gain * (tap.src == 0 ? segLine[s] : tap.src == 1 ? apLine[s] : transAp[s].line).read (tap.delay);

        float w0 = earlyGain * e[0] + reverbGain * t[0];
        float w1 = earlyGain * e[1] + reverbGain * t[1];
        const float wl = widthCos * w0 + widthSin * w1;
        const float wr = widthSin * w0 + widthCos * w1;
        float yl = wl, yr = wr;
        if (eqOn)
        {
            yl = outFilter[0].process (yl);
            yr = outFilter[1].process (yr);
        }
        if (eqActive)
            for (int b = 0; b < kEqBands; ++b)
            {
                yl = eqFilter[0][b].process (yl);
                yr = eqFilter[1][b].process (yr);
            }

        io[0][i] = dryGain * inLine[0].read (latency) + wetGain * yl;
        io[1][i] = dryGain * inLine[1].read (latency) + wetGain * yr;
    }
}

// ---------------------------------------------------------------------------
int Engine::earlyBars (const float* p, Bar* out, int maxBars)
{
    float a[model::kNumErSame + model::kNumErCross];
    anchorGains (model::kErAnchors, stepIndex (kEarlyAttack, p[kEarlyAttack]), a);
    float mx = 0;
    for (float x : a) mx = std::max (mx, x);
    const double slope = stepValue (kEarlySlope, p[kEarlySlope]);
    int k = 0;
    for (int i = 0; i < model::kNumErSame && k < maxBars; ++i)
    {
        const double f = slopeFreq (slope, model::kErSlopeWeightSame[i]);
        out[k++] = { (float) model::kErFracSame[0][i], a[i] / mx, (float) (1.0 - f / 20000.0) };
    }
    for (int i = 0; i < model::kNumErCross && k < maxBars; ++i)
    {
        const double f = slopeFreq (slope, model::kErSlopeWeightCross[i]);
        out[k++] = { (float) model::kErFracCross[0][i], a[model::kNumErSame + i] / mx, (float) (1.0 - f / 20000.0) };
    }
    std::sort (out, out + k, [] (const Bar& x, const Bar& y) { return x.time < y.time; });
    return k;
}

int Engine::envelopeBars (const float* p, Bar* out, int maxBars)
{
    float a[model::kNumEntries];
    anchorGains (model::kEnvAnchors, stepIndex (kEnvAttack, p[kEnvAttack]), a);
    float mx = 0;
    for (float x : a) mx = std::max (mx, x);
    const double slope = stepValue (kEnvSlope, p[kEnvSlope]);
    int k = 0;
    for (int side = 0; side < 2; ++side)
        for (int j = 0; j < model::kNumEntries && k < maxBars; ++j)
        {
            const double f = slopeFreq (slope, model::kEnvSlopeWeight[j]);
            out[k++] = { (float) model::kEntryFrac[side][j], a[j] / mx, (float) (1.0 - f / 20000.0) };
        }
    std::sort (out, out + k, [] (const Bar& x, const Bar& y) { return x.time < y.time; });
    return k;
}

void Engine::printAllpassCoefficients()
{
    updateInternals();
    std::printf ("apA");
    for (auto& ap : transAp) std::printf (" %.6f", ap.g);
    std::printf ("\napB");
    for (auto& ap : transAp) std::printf (" %.6f", ap.gb);
    std::printf ("\napD");
    for (auto& ap : transAp) std::printf (" %d", ap.delay);
    std::printf ("\ntrG");
    for (int s = 0; s < model::kNumSegments; ++s) std::printf (" %.6f", trans[(size_t) s].gain);
    std::printf ("\ntrD");
    for (int s = 0; s < model::kNumSegments; ++s) std::printf (" %d", trans[(size_t) s].readDelay + transAp[(size_t) s].delay);
    std::printf ("\n");
}

} // namespace fx
