// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

#pragma once
// Five-band equaliser for the reverb signal: low shelf, three bells, high shelf
// (RBJ cookbook biquads). Plain C++, shared by the engine and the GUI curve.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace fx
{

constexpr int kEqBands = 5;
enum EqType { eqLowShelf = 0, eqBell, eqHighShelf };

inline int eqBandType (int band) { return band == 0 ? eqLowShelf : band == kEqBands - 1 ? eqHighShelf : eqBell; }

struct EqBand
{
    double freq = 1000.0, gainDb = 0.0, q = 0.71;
    bool operator!= (const EqBand& o) const { return freq != o.freq || gainDb != o.gainDb || q != o.q; }
};

constexpr double kEqDefaultFreq[kEqBands] { 100.0, 300.0, 1000.0, 3500.0, 10000.0 };
inline EqBand eqDefaultBand (int band) { return { kEqDefaultFreq[band], 0.0, eqBandType (band) == eqBell ? 1.0 : 0.71 }; }

// everything the EQ stores in a preset (the output filter is part of the normal parameters)
struct EqSettings
{
    bool on = true;
    std::array<EqBand, kEqBands> bands { eqDefaultBand (0), eqDefaultBand (1), eqDefaultBand (2), eqDefaultBand (3), eqDefaultBand (4) };
    bool sameAs (const EqSettings& o) const
    {
        if (on != o.on) return false;
        for (int b = 0; b < kEqBands; ++b)
        {
            const auto &x = bands[(size_t) b], &y = o.bands[(size_t) b];
            if (std::abs (x.gainDb - y.gainDb) > 0.01 || std::abs (std::log (x.freq / y.freq)) > 1e-3 || std::abs (std::log (x.q / y.q)) > 1e-3)
                return false;
        }
        return true;
    }
};

struct EqCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; // normalised (a0 = 1)
};

inline EqCoeffs eqCoeffs (int type, const EqBand& b, double sampleRate)
{
    const double pi = 3.14159265358979323846;
    const double f = std::clamp (b.freq, 10.0, sampleRate * 0.49);
    const double A = std::pow (10.0, b.gainDb / 40.0);
    const double w0 = 2.0 * pi * f / sampleRate, cw = std::cos (w0), sw = std::sin (w0);
    const double alpha = sw / (2.0 * std::max (0.1, b.q));
    double b0, b1, b2, a0, a1, a2;
    if (type == eqBell)
    {
        b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A;
        a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A;
    }
    else
    {
        const double s = 2.0 * std::sqrt (A) * alpha;
        if (type == eqLowShelf)
        {
            b0 = A * ((A + 1) - (A - 1) * cw + s); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - s);
            a0 = (A + 1) + (A - 1) * cw + s;       a1 = -2 * ((A - 1) + (A + 1) * cw);    a2 = (A + 1) + (A - 1) * cw - s;
        }
        else
        {
            b0 = A * ((A + 1) + (A - 1) * cw + s); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - s);
            a0 = (A + 1) - (A - 1) * cw + s;       a1 = 2 * ((A - 1) - (A + 1) * cw);      a2 = (A + 1) - (A - 1) * cw - s;
        }
    }
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

inline double eqMagnitudeDb (const EqCoeffs& c, double freq, double sampleRate)
{
    const double w = 2.0 * 3.14159265358979323846 * freq / sampleRate;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    const auto h = (c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2);
    return 20.0 * std::log10 (std::max (std::abs (h), 1e-9));
}

} // namespace fx
