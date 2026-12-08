// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once
// Concert-PHX reverb engine: plain C++, no framework dependencies.
//
// Signal flow:
//   input -> latency -> predelay -> diffuser (pre-delay + 2 Schroeder allpasses per side)
//     -> early reflections: 8 same-side + 5 cross taps per side, one-pole "slope" per tap
//     -> envelope: 7 taps per side injected into a ring of 10 delay segments
//        each segment emits a fixed set of sparse output taps (L/R alternating)
//        segment -> next segment through allpass, crossover shelf, damping and decay
//   (early * level + tail * level) -> width rotation -> output filter -> 5-band EQ -> equal-power mix

#include "Eq.h"
#include "ModelData.h"
#include "Params.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace fx
{

class DelayLine
{
public:
    void allocate (int maxDelay);
    void clear();
    inline void push (float x) noexcept
    {
        pos = (pos + 1) & mask;
        buf[(size_t) pos] = x;
    }
    // delay 0 = most recently pushed sample
    inline float read (int d) const noexcept { return buf[(size_t) ((pos - d) & mask)]; }
    int capacity() const { return mask + 1; }

private:
    std::vector<float> buf;
    int mask = 0, pos = 0;
};

struct OnePole
{
    float a = 0.0f, z = 0.0f; // y = (1-a) x + a y1
    inline float process (float x) noexcept { z = x + a * (z - x); return z; }
};

struct Allpass
{
    DelayLine line;
    int delay = 1;
    float g = 0.0f;   // feed-forward coefficient
    float gb = 0.0f;  // feedback coefficient (== g for a plain Schroeder allpass)
    bool split = false;
    int form = 0; // 0: v = x + g vd, y = vd - g v;  1: y = vd - g x, v = x + g y
    inline float process (float x) noexcept
    {
        const float vd = line.read (delay - 1);
        if (form == 1)
        {
            const float y = vd - g * x;
            line.push (x + (split ? gb : g) * y);
            return y;
        }
        const float v = x + (split ? gb : g) * vd;
        line.push (v);
        return vd - g * v;
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    inline float process (float x) noexcept
    {
        const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
    void reset() { x1 = x2 = y1 = y2 = 0; }
};

// Tank modulation: every segment allpass coefficient follows
// g_s(t) = g_s * (1 + sign_s * depth * m(t)), m(t) a triangle between -1 and +1 whose first
// ramp is fixed (+1 at 0.10 s falling to -1 at 1.235 s after processing start) and whose
// later half periods are random in [1.0, 1.3] s.
class TankModulator
{
public:
    void reset (double sampleRate, uint32_t seed, double startOffsetSeconds, double firstCorner = 1.26);
    void setHalfPeriods (const std::vector<double>& seconds) { fixedHalf = seconds; }
    inline float next() noexcept
    {
        if (holdSamples > 0) { --holdSamples; return m; }
        m += slope;
        if (--remaining <= 0)
        {
            m = slope < 0 ? -1.0f : 1.0f;
            startHalf (slope < 0 ? +1 : -1);
        }
        return m;
    }
    float value() const { return m; }

private:
    void startHalf (int direction);
    double sr = 48000.0;
    float m = 1.0f, slope = 0.0f;
    int64_t remaining = 0, holdSamples = 0;
    uint32_t rng = 1;
    std::vector<double> fixedHalf;
    size_t halfIndex = 0;
};

// Level gate: the tank allpass coefficient is scaled by
// M = idle + (1 - idle) * u. Detector: s = L + R before the predelay, per block of `blockLen`
// samples: env = 0.04506 env + 0.95494 max|s|, trigger when env >= 0.125. A trigger starts a
// linear 50 ms attack from the current u (unless one is running) and resets the release clock;
// release u = clip((t0 - tau) / D, 0, 1), D = max(Dn, 0.2535 s), t0 = min(1.2 Dn, Dn + 0.5 s),
// Dn = 0.3280 * RT[s] * size[m] / 21 (in seconds, RT of the quantised parameter).
struct LevelGate
{
    float idle = 0.1f;
    int blockLen = 32;
    double fs = 48000.0;
    double D = 1.0, t0 = 1.0;
    float env = 0.0f, peak = 0.0f, u = 1.0f, ramp = 1.0f, slope = 0.0f;
    bool attacking = false;
    int pos = 0;
    int64_t tau = 0;
    double dnScale = 1.0, attackSec = 0.050, envCoef = 0.04506, trigLevel = 0.125, startSec = 0.09;
    double startD = -1.0, startT0 = -1.0; // release law of the startup state (seconds, < 0: current)
    bool fromStart = false;
    bool useKdTable = true;
    void setTimes (double rtSeconds, double sizeMetres, double rtNorm)
    {
        // release factor KD = 0.3280 with the internally quantised Reverb Time
        // (127-level quantisation)
        (void) rtNorm;
        const double kd = useKdTable ? 0.3280 : 0.3273;
        const double dn = dnScale * kd * rtSeconds * sizeMetres / 21.0 * fs;
        D = std::max (dn, 0.2535 * fs);
        t0 = std::min (1.2 * dn, dn + 0.5 * fs);
    }
    void start()
    {
        // at processing start the gate is open and releases as if triggered at ~0.09 s
        env = peak = 0.0f; attacking = false; pos = 0;
        tau = -(int64_t) std::llround (startSec * fs);
        fromStart = startD > 0.0;
        u = release();
    }
    inline float release() const noexcept
    {
        if (fromStart) return (float) std::clamp ((startT0 * fs - (double) tau) / (startD * fs), 0.0, 1.0);
        return (float) std::clamp ((t0 - (double) tau) / D, 0.0, 1.0);
    }
    inline float process (float s) noexcept
    {
        peak = std::max (peak, std::fabs (s));
        ++tau;
        if (attacking) { ramp += slope; if (ramp >= 1.0f) { ramp = 1.0f; attacking = false; } }
        if (++pos >= blockLen)
        {
            pos = 0;
            env = (float) envCoef * env + (1.0f - (float) envCoef) * peak;
            peak = 0.0f;
            if (env >= (float) trigLevel)
            {
                // the trigger belongs to the block that just ended: clocks restart at its first sample
                if (! attacking)
                {
                    const float start = u;
                    attacking = true;
                    slope = (1.0f - start) / (float) (attackSec * fs);
                    ramp = std::min (1.0f, start + slope * (float) blockLen);
                }
                tau = blockLen;
                fromStart = false;
            }
        }
        const float rel = release();
        u = attacking ? std::min (ramp, rel) : rel;
        return idle + (1.0f - idle) * u;
    }
};

class Engine
{
public:
    Engine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    // normalised 0..1 parameters (steps and values: Params.h)
    void setParameter (int id, float normalised);
    float getParameter (int id) const { return params[(size_t) id]; }

    void setEvenPowerMix (bool b) { evenPowerMix = b; }
    // EQ of the reverb signal: output (cut) filter followed by 5 bands. Off bypasses all of it;
    // the bands are also skipped while flat
    void setEqEnabled (bool on) { if (on != eqOn) { eqOn = on; eqDirty = true; eqRestart = on; } }
    void setEqBand (int band, double freqHz, double gainDb, double q)
    {
        const EqBand b { freqHz, gainDb, q };
        if (band >= 0 && band < kEqBands && b != eqBands[(size_t) band]) { eqBands[(size_t) band] = b; eqDirty = true; }
    }
    // tank modulation (on by default); seed and start offset mainly for measurements
    void setModulation (bool on) { modOn = on; dirty = true; }
    void setModulationSeed (uint32_t s) { modSeed = s; }
    void setModulationStartOffset (double seconds) { modOffset = seconds; }
    void setModulationHalfPeriods (const std::vector<double>& s) { modulator.setHalfPeriods (s); }
    void setModulationReference (float m) { modRef = m; dirty = true; }
    void setGateTuning (double dnScale, double attackSec, double startSec = 0.09) { gate.dnScale = dnScale; gate.attackSec = attackSec; gate.startSec = startSec; dirty = true; }
    void setGateStartLaw (double dSec, double t0Sec) { gate.startD = dSec; gate.startT0 = t0Sec; dirty = true; }
    void setAllpassForm (int f) { for (auto& ap : transAp) ap.form = f; }
    void setGateKdTable (bool on) { gate.useKdTable = on; dirty = true; }
    void setRtExact (bool on) { rtExact = on; dirty = true; }
    void setRtQuant (bool on) { rtQuant = on; dirty = true; }
    void setLevelGate (bool on) { gateOn = on; dirty = true; }
    // physical tank model: one allpass coefficient per type (measured with the gate open),
    // modulated and gated at run time - replaces the fitted coefficient tables
    void setPhysicalAllpass (bool on) { physAp = on; dirty = true; }
    void setModulationFirstCorner (double seconds) { modFirstCorner = seconds; }

    // the input high-pass skips isolated impulses in silence (block logic below);
    // offline impulse-response renders can switch it off
    void setInputHighpass (bool b) { inputHp = b; }
    // calibration only: shift a single segment tap (samples at the running rate)
    void addTapShift (int seg, int tap, int d) { tapShifts.push_back ({ seg, tap, d }); dirty = true; }
    // calibration only: keep only output taps of segments in segMask with source in srcMask
    void setTapMask (int segMask, int srcMask) { tapSegMask = segMask; tapSrcMask = srcMask; dirty = true; }
    void setTapOnly (int seg, int tap) { tapOnlySeg = seg; tapOnlyIdx = tap; dirty = true; }
    void setEntryMask (int m) { entryMask = m; dirty = true; } // bit side*7+j
    void addEntryShift (int idx, int d) { entryShift[(size_t) std::clamp (idx, 0, 13)] += d; dirty = true; } // idx side*7+j
    void printAllpassCoefficients(); // calibration only
    void setLineTapScale (const float* g) { for (int i = 0; i < model::kNumSegments; ++i) lineTapScale[(size_t) i] = g[i]; dirty = true; }
    void setHighpassAlwaysActive (bool b) { hpAlways = b; } // calibration only
    // calibration only: transition delays in samples at the running rate (0 = model value)
    void setAllpassOverride (const int* d) { for (int i = 0; i < model::kNumSegments; ++i) apOverride[(size_t) i] = d[i]; dirty = true; }
    void setTransitionOverride (const int* d) { for (int i = 0; i < model::kNumSegments; ++i) transOverride[(size_t) i] = d[i]; dirty = true; }

    // in-place stereo processing (mono hosts: pass the same buffer twice)
    void process (float* left, float* right, int numSamples);

    int getLatencySamples() const { return latency; }

    // --- display helpers for the GUI (normalised 0..1 bar gains, red = filtered)
    struct Bar { float time, gain, darkness; };
    static int earlyBars (const float* p, Bar* out, int maxBars);
    static int envelopeBars (const float* p, Bar* out, int maxBars);

private:
    void updateInternals();
    void allocateBuffers();
    int scaleDelay (int samples48k) const;
    int scaleDiffuser (int samples48k) const;

    double sr = 48000.0;
    double srScale = 1.0;
    double baseRate = 48000.0;
    int rateFactor = 1;
    int latency = 32;
    std::array<float, kNumDspParams> params {};
    bool dirty = true;
    bool evenPowerMix = true;

    // --- delay buffers
    DelayLine inLine[2];   // dry input (latency)
    DelayLine wetLine[2];  // high-passed wet input: latency + predelay + diffuser pre-delay
    Allpass diffAp[2][4];
    int diffNumAp = 2;
    DelayLine diffOut[2];  // diffuser output history (ER + envelope taps)
    DelayLine segLine[model::kNumSegments];
    DelayLine apLine[model::kNumSegments]; // output of each segment allpass
    Allpass transAp[model::kNumSegments];
    OnePole transShelf[model::kNumSegments];
    OnePole transDamp[model::kNumSegments];

    // --- derived parameters
    int predelaySamples = 0;
    int diffPre = 0;

    struct ErTap { int side, out, delay; float gain; OnePole lp; };
    std::array<ErTap, 2 * (model::kNumErSame + model::kNumErCross)> er {};

    struct Entry { int side, seg, delay; float gain; OnePole lp; };
    std::array<Entry, 2 * model::kNumEntries> entries {};

    struct SegTap { int delay; int ch; float gain; int src; };
    std::vector<SegTap> segTaps[model::kNumSegments];

    struct Transition
    {
        int next = 0;
        int readDelay = 1;  // pure delay part (before the allpass)
        float gain = 0.0f;  // decay (incl. sign)
        float shelfLow = 1.0f, shelfHigh = 1.0f;
        bool damped = false;
        bool fromLine = false;
    };
    std::array<Transition, model::kNumSegments> trans {};

    float earlyGain = 1.0f, reverbGain = 1.0f;
    float widthCos = 1.0f, widthSin = 0.0f;
    float dryGain = 0.0f, wetGain = 1.0f;
    int filterType = 0;
    Biquad outFilter[2];
    bool eqOn = true, eqActive = false, eqDirty = true, eqRestart = false; // on: hosts without the switch (render tool) keep the cut filter
    std::array<EqBand, kEqBands> eqBands {};
    Biquad eqFilter[2][kEqBands];
    void updateEq();
    bool tailActive = true;
    bool inputHp = true;
    bool hpAlways = false;

    std::array<int, model::kNumSegments> transOverride {}, apOverride {};
    struct TapShift { int seg, tap, d; };
    std::vector<TapShift> tapShifts;
    int tapSegMask = 0x3ff, tapSrcMask = 7, tapOnlySeg = -1, tapOnlyIdx = -1, entryMask = 0x3fff;
    std::array<int, 14> entryShift {};
    std::array<float, model::kNumSegments> lineTapScale { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    float dcR = 0.99f, dcX1[2] {}, dcY1[2] {};
    // the wet-input high-pass is skipped in 32-sample blocks considered silent:
    // per channel: the last output sample of each 32-sample block feeds an envelope
    // (-6 dB per block); the next block is filtered when the envelope is >= -95 dBFS
    float dcEnv[2] {};
    bool dcActive[2] {};
    int blockPos = 0;
    float erInScale = 1.0f, entryInScale = 1.0f;

    std::vector<float> segInput; // per-sample scratch (size kNumSegments)

    // tank modulation
    TankModulator modulator;
    bool modOn = true;
    uint32_t modSeed = 0;
    double modOffset = 0.0;
    float modDepth = 0.0f, modRef = 0.0f;
    std::array<float, model::kNumSegments> apBaseA {}, apBaseB {}, modSign {};
    LevelGate gate;
    bool gateOn = true;
    bool physAp = true;
    bool rtExact = true;
    bool rtQuant = true;
    double modFirstCorner = -1.0; // < 0: random from the seed (mean without seed)
    int modType = 2;
};

} // namespace fx
