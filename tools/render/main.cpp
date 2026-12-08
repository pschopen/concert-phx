// Concert-PHX - open source algorithmic reverb
// Copyright (C) 2026 pschopen, GPL-3.0-or-later

// Offline renderer for calibration: renders the impulse response of the engine.
//   feenx-render out.raw seconds [in=impulse|impulseL|impulseR] [sr=48000] [pN=value ...]
//   feenx-render --cal cal.txt ...   (override loop calibration constants)
// Output: raw float32, stereo interleaved, impulse at sample 0.

#include "dsp/Engine.h"
#include "dsp/LoopLaw.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static void loadCalibration (const char* path)
{
    FILE* f = std::fopen (path, "r");
    if (! f) return;
    auto& c = fx::gLoopCalibration;
    char key[64];
    while (std::fscanf (f, "%63s", key) == 1)
    {
        auto rd = [&] (float* dst, int n) { for (int i = 0; i < n; ++i) if (std::fscanf (f, "%f", dst + i) != 1) return; };
        if (! std::strcmp (key, "rtRef")) rd (c.rtRef, 3);
        else if (! std::strcmp (key, "fixedLoss")) rd (&c.fixedLoss, 1);
        else if (! std::strcmp (key, "apGain")) rd (&c.apGain, 1);
        else if (! std::strcmp (key, "apFraction")) rd (&c.apFraction, 1);
        else if (! std::strcmp (key, "midShelfDepth")) rd (&c.midShelfDepth, 1);
        else if (! std::strcmp (key, "lowShelfDepth")) rd (&c.lowShelfDepth, 1);
        else if (! std::strcmp (key, "dampGroupA")) rd (c.dampGroupA, 11);
        else if (! std::strcmp (key, "dampGroupB")) rd (c.dampGroupB, 11);
        else if (! std::strcmp (key, "dampGroupC")) rd (c.dampGroupC, 11);
        else if (! std::strcmp (key, "apA")) rd (&c.apOverrideA, 1);
        else if (! std::strcmp (key, "apSegA")) rd (c.apSegA, 10);
        else if (! std::strcmp (key, "transGain")) rd (c.transGainScale, 10);
        else if (! std::strcmp (key, "dampWB")) rd (&c.dampWB, 1);
        else if (! std::strcmp (key, "dampWC")) rd (&c.dampWC, 1);
        else if (! std::strcmp (key, "dampFc")) rd (&c.dampFcScale, 1);
        else if (! std::strcmp (key, "dampTop")) rd (&c.dampTop, 1);
        else if (! std::strcmp (key, "transFromLine")) { float v; rd (&v, 1); c.transFromLine = (int) v; }
        else if (! std::strcmp (key, "apSegB")) rd (c.apSegB, 10);
        else if (! std::strcmp (key, "apB")) rd (&c.apOverrideB, 1);
        else if (! std::strcmp (key, "transMask")) { float v; rd (&v, 1); c.transMask = (int) v; }
        else if (! std::strcmp (key, "apDelays")) { float v[10]; rd (v, 10); for (int i = 0; i < 10; ++i) c.apDelayOverride[i] = (int) v[i]; }
    }
    std::fclose (f);
}

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf (stderr, "usage: feenx-render out.raw seconds [in=..] [sr=..] [pN=v..] [cal=file]\n");
        return 1;
    }
    const char* out = argv[1];
    const double secs = std::atof (argv[2]);
    double sr = 48000.0;
    std::string input = "impulse";
    fx::Engine eng;
    if (std::getenv ("FEENX_SLEEP")) eng.setInputHighpass (false);
    if (std::getenv ("FEENX_HP_ALWAYS")) eng.setHighpassAlwaysActive (true);
    if (const char* ls = std::getenv ("FEENX_LINESCALE"))
    {
        float g[10] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
        std::sscanf (ls, "%f,%f,%f,%f,%f,%f,%f,%f,%f,%f", g, g + 1, g + 2, g + 3, g + 4, g + 5, g + 6, g + 7, g + 8, g + 9);
        eng.setLineTapScale (g);
    }
    if (const char* em = std::getenv ("FEENX_ENTRYMASK"))
        eng.setEntryMask ((int) std::strtol (em, nullptr, 0));
    if (const char* es = std::getenv ("FEENX_ENTRYSHIFT"))
    {
        // "idx:delta,..." with idx = side * 7 + entry
        const char* q = es; int ix, dl, nr;
        while (std::sscanf (q, "%d:%d%n", &ix, &dl, &nr) == 2) { eng.addEntryShift (ix, dl); q += nr; if (*q == ',') ++q; }
    }
    if (const char* to = std::getenv ("FEENX_TAPONLY"))
    {
        int sg = -1, k = -1;
        std::sscanf (to, "%d,%d", &sg, &k);
        eng.setTapOnly (sg, k);
    }
    if (const char* tm = std::getenv ("FEENX_TAPMASK"))
    {
        int sm = 0x3ff, rm = 7;
        std::sscanf (tm, "%i,%i", &sm, &rm);
        eng.setTapMask (sm, rm);
    }
    if (const char* ts = std::getenv ("FEENX_TAPSHIFT"))
    {
        // "seg:tap:delta,seg:tap:delta,..."
        const char* q = ts;
        int sg, tp, dl, nread;
        while (std::sscanf (q, "%d:%d:%d%n", &sg, &tp, &dl, &nread) == 3)
        {
            eng.addTapShift (sg, tp, dl);
            q += nread;
            if (*q == ',') ++q; else break;
        }
    }
    if (const char* tr = std::getenv ("FEENX_TRANS"))
    {
        int d[10] = {};
        std::sscanf (tr, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", d, d + 1, d + 2, d + 3, d + 4, d + 5, d + 6, d + 7, d + 8, d + 9);
        eng.setTransitionOverride (d);
    }
    if (const char* ap = std::getenv ("FEENX_AP"))
    {
        int d[10] = {};
        std::sscanf (ap, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", d, d + 1, d + 2, d + 3, d + 4, d + 5, d + 6, d + 7, d + 8, d + 9);
        eng.setAllpassOverride (d);
    }
    std::vector<std::pair<int, float>> ps;
    for (int i = 3; i < argc; ++i)
    {
        std::string a = argv[i];
        if (a.rfind ("sr=", 0) == 0) sr = std::atof (a.c_str() + 3);
        else if (a.rfind ("in=", 0) == 0) input = a.substr (3);
        else if (a.rfind ("cal=", 0) == 0) loadCalibration (a.c_str() + 4);
        else if (a.rfind ("linearmix", 0) == 0) eng.setEvenPowerMix (false);
        else if (a[0] == 'p' && a.find ('=') != std::string::npos)
            ps.emplace_back (std::atoi (a.c_str() + 1), (float) std::atof (a.c_str() + a.find ('=') + 1));
    }
    if (const char* mo = std::getenv ("FEENX_MOD")) eng.setModulation (std::atoi (mo) != 0);
    if (const char* ms = std::getenv ("FEENX_MOD_SEED")) eng.setModulationSeed ((uint32_t) std::strtoul (ms, nullptr, 0));
    // renders start 1 s after processing started (modulation and gate settled)
    eng.setModulationStartOffset (std::getenv ("FEENX_MOD_OFFSET") ? std::atof (std::getenv ("FEENX_MOD_OFFSET")) : 1.0);
    if (const char* mh = std::getenv ("FEENX_MOD_HALF"))
    {
        std::vector<double> h;
        for (const char* q = mh; *q; )
        {
            char* e = nullptr; const double v = std::strtod (q, &e);
            if (e == q) break;
            h.push_back (v); q = e; if (*q == ',') ++q;
        }
        eng.setModulationHalfPeriods (h);
    }
    if (const char* mr = std::getenv ("FEENX_MOD_REF")) eng.setModulationReference ((float) std::atof (mr));
    if (const char* ph = std::getenv ("FEENX_PHYS")) eng.setPhysicalAllpass (std::atoi (ph) != 0);
    if (const char* fc = std::getenv ("FEENX_MOD_CORNER")) eng.setModulationFirstCorner (std::atof (fc));
    if (const char* gt = std::getenv ("FEENX_GATE")) eng.setLevelGate (std::atoi (gt) != 0);
    if (const char* rx = std::getenv ("FEENX_RTEXACT")) eng.setRtExact (std::atoi (rx) != 0);
    if (const char* rq = std::getenv ("FEENX_RTQUANT")) eng.setRtQuant (std::atoi (rq) != 0);
    if (const char* af = std::getenv ("FEENX_APFORM")) eng.setAllpassForm (std::atoi (af));
    if (const char* sd = std::getenv ("FEENX_GATE_STARTD")) eng.setGateStartLaw (std::atof (sd), std::atof (std::getenv ("FEENX_GATE_STARTT0")));
    if (const char* kt = std::getenv ("FEENX_GATE_KDTAB")) eng.setGateKdTable (std::atoi (kt) != 0);
    if (const char* gd = std::getenv ("FEENX_GATE_DN")) eng.setGateTuning (std::atof (gd), std::getenv ("FEENX_GATE_ATT") ? std::atof (std::getenv ("FEENX_GATE_ATT")) : 0.050,
                                                                    std::getenv ("FEENX_GATE_START") ? std::atof (std::getenv ("FEENX_GATE_START")) : 0.09);
    eng.prepare (sr, 512);
    for (auto& [id, v] : ps)
        eng.setParameter (id, v);
    eng.reset();
    if (std::getenv ("FEENX_PRINT_AP")) eng.printAllpassCoefficients();

    const int total = (int) (secs * sr);
    std::vector<float> L ((size_t) total, 0.0f), R ((size_t) total, 0.0f);
    if (input == "impulse" || input == "impulseL") L[0] = 1.0f;
    if (input == "impulse" || input == "impulseR") R[0] = 1.0f;
    if (input == "file" && std::getenv ("INFILE"))
    {
        // raw float32 stereo interleaved
        if (FILE* fi = std::fopen (std::getenv ("INFILE"), "rb"))
        {
            for (int i = 0; i < total; ++i)
            {
                float s2[2] = { 0, 0 };
                if (std::fread (s2, 4, 2, fi) != 2) break;
                L[(size_t) i] = s2[0]; R[(size_t) i] = s2[1];
            }
            std::fclose (fi);
        }
    }
    for (int pos = 0; pos < total; pos += 512)
    {
        const int n = std::min (512, total - pos);
        eng.process (L.data() + pos, R.data() + pos, n);
    }
    FILE* f = std::fopen (out, "wb");
    for (int i = 0; i < total; ++i)
    {
        const float s[2] = { L[(size_t) i], R[(size_t) i] };
        std::fwrite (s, 4, 2, f);
    }
    std::fclose (f);
    return 0;
}
