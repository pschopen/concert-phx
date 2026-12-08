#!/usr/bin/env python3
"""Concert-PHX factory presets.

Builds data/presets.json from the room descriptions below: every preset is written
as a space (kind, size in metres, reverb time, predelay, tone) and turned into the
22 normalised parameter values here.

    python3 tools/presets/make_presets.py               # writes data/presets.json
    python3 tools/presets/make_presets.py --calibrate   # first measures the decay of changed presets
                                                        # (needs build/feenx-render)

The reverb time of a preset (rt) is the decay you hear: the mid-frequency T20 (500 Hz and 1 kHz) of
the tail. The engine's Reverb Time control does not give that directly - larger spaces ring longer
than the control says, small ones shorter - so the control value is found by rendering the preset
with build/feenx-render. The results are kept in tools/presets/decay_calibration.json, so the
plugin build does not need the renderer; --calibrate updates the entries whose preset changed.
The control never goes above rt: a small room that already decays faster than rt keeps rt on the
control.

Parameter steps come from src/dsp/ParamTables.inc (the same tables the plugin uses).
"""

import bisect
import hashlib
import json
import math
import os
import re
import subprocess
import sys
import tempfile

import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
TABLES = os.path.join(ROOT, "src", "dsp", "ParamTables.inc")
OUT = os.path.join(ROOT, "data", "presets.json")
CAL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "decay_calibration.json")
RENDER = os.path.join(ROOT, "build", "feenx-render")

NAMES = ["mix", "diffusion", "reverbType", "diffSize", "predelay", "earlyAttack", "earlyTime", "earlySlope",
         "envAttack", "envTime", "envSlope", "reverbSize", "reverbTime", "xoverFreq", "lowMidBal", "dampFreq",
         "dampFactor", "earlyLevel", "reverbLevel", "width", "filterType", "outFreq"]
P = {n: i for i, n in enumerate(NAMES)}

# ---------------------------------------------------------------------------------------------
# step tables


def _load_tables():
    txt = open(TABLES).read()

    def arr(kind, i):
        body = re.search(r"k%s_%d\[\] = \{(.*?)\};" % (kind, i), txt, re.S).group(1)
        return [float(x.strip().rstrip("f")) for x in body.split(",") if x.strip()]

    return [dict(lo=arr("Lo", i), val=arr("Val", i)) for i in range(len(NAMES))]


T = _load_tables()


def step_index(p, v):
    lo = T[p]["lo"]
    return max(0, min(bisect.bisect_right(lo, min(max(v, 0.0), 1.0) + 0.00005) - 1, len(lo) - 1))


def norm_for_step(p, s):
    t = T[p]
    n = len(t["lo"])
    s = max(0, min(s, n - 1))
    lo = t["lo"][s]
    hi = t["lo"][s + 1] if s + 1 < n else 1.0
    if n > 1:
        exact = s / (n - 1)
        if exact >= lo - 0.00003 and (exact < hi or s == n - 1):
            return exact
    return 1.0 if s == n - 1 else 0.5 * (lo + hi)


def norm_for_value(p, x, log=False):
    vals = T[p]["val"]
    if log:
        best = min(range(len(vals)), key=lambda i: abs(math.log((vals[i] + 1e-3) / (x + 1e-3))))
    else:
        best = min(range(len(vals)), key=lambda i: abs(vals[i] - x))
    return norm_for_step(p, best)


# names of the switch steps (as shown by the plugin)
STEP_NAMES = {
    "reverbType": ["Plate", "Chamber", "Hall"],
    "width": ["Narrow", "Less", "Normal", "More", "Wide"],
    "filterType": ["Low-pass 6", "Low-pass 12", "High-pass 6", "High-pass 12"],
}


def norm_for_label(p, label):
    names = STEP_NAMES.get(NAMES[p])
    if names is not None:
        return norm_for_step(p, names.index(label))
    if NAMES[p] == "diffSize":
        return norm_for_step(p, 0) if label == "Linked" else norm_for_value(p, float(label.lstrip("x")))
    raise ValueError((NAMES[p], label))


# ---------------------------------------------------------------------------------------------
# how a space becomes parameters

# Character of the three engine types and of rooms. The values follow the usual ranges of
# classic factory sets for this kind of reverb: halls with moderate diffusion, chambers and
# plates dense, all of them rolled off with a gentle low-pass around 4 kHz, damping from about
# 4 kHz (halls, chambers) or 6.5 kHz (plates).
KIND = {
    "Hall":    dict(diff=66, eAtt=44, eSlope=5250, envAtt=46, envSlope=2500, xover=500, lowMid=38, damp=4000, dampX=5,
                    eLvl=-4.0, rLvl=-2.0, out=4250, filter="Low-pass 6"),
    "Chamber": dict(diff=94, eAtt=42, eSlope=5250, envAtt=42, envSlope=2400, xover=250, lowMid=64, damp=4000, dampX=5,
                    eLvl=-4.5, rLvl=-2.0, out=4250, filter="Low-pass 12"),
    "Plate":   dict(diff=100, eAtt=44, eSlope=5250, envAtt=46, envSlope=4000, xover=400, lowMid=50, damp=6750, dampX=5,
                    eLvl=-4.0, rLvl=-2.5, out=4250, filter="Low-pass 6"),
}

# Rooms and ambiences (any engine): mostly early reflections, the tail far down.
ROOM = dict(diff=80, eAtt=42, eSlope=2100, envAtt=36, envSlope=1900, xover=440, lowMid=57, damp=6500, dampX=6,
            eLvl=0.0, rLvl=-7.5, out=3750, filter="Low-pass 12")

TONE = {  # multipliers / offsets for a darker or brighter version of the same space
    "dark":   dict(damp=0.65, out=0.65, eSlope=0.7, envSlope=0.8, dampX=-1),
    "warm":   dict(damp=0.8, out=0.8, eSlope=0.85, envSlope=0.9, lowMid=-6),
    "bright": dict(damp=1.45, out=1.5, eSlope=1.4, envSlope=1.3, dampX=1),
}


def early_time(kind, size, room):
    """Length of the early reflection pattern (ms): grows with the size of the space."""
    if room:
        return 55 + 2.2 * size
    return {"Hall": 17 + 1.7 * size, "Chamber": 50 + 1.0 * size, "Plate": 30 + 0.75 * size}[kind]


def space(kind, size, rt, pre, tone=None, room=False, **o):
    """Parameter values (units) for a space; keyword arguments override single values.
    rt is the decay you hear (mid-frequency T20); the control value is calibrated from it."""
    k = dict(KIND[kind])
    if room:
        k.update(ROOM)
    e_time = early_time(kind, size, room)
    env_time = e_time * {"Hall": 1.2, "Chamber": 1.0, "Plate": 1.25}[kind] if not room else e_time
    s = dict(kind=kind, room=room, size=size, rt=rt, pre=pre, diff=k["diff"], diffSize="Linked", eAtt=k["eAtt"],
             eTime=e_time, eSlope=k["eSlope"], envAtt=k["envAtt"], envTime=env_time, envSlope=k["envSlope"],
             xover=k["xover"], lowMid=k["lowMid"], damp=k["damp"], dampX=k["dampX"], eLvl=k["eLvl"], rLvl=k["rLvl"],
             width="Normal", filter=k["filter"], out=k["out"])
    if tone:
        for key, f in TONE[tone].items():
            if key in ("dampX", "lowMid"):
                s[key] += f
            else:
                s[key] *= f
    s.update(o)
    return s


def values(s, control=None):
    """Normalised parameter values; control = Reverb Time control setting (default: rt itself)."""
    v = [0.0] * len(NAMES)
    v[P["mix"]] = 1.0  # factory presets are wet; loading a preset keeps the Mix setting anyway
    v[P["diffusion"]] = norm_for_value(P["diffusion"], round(s["diff"]))
    v[P["reverbType"]] = norm_for_label(P["reverbType"], s["kind"])
    v[P["diffSize"]] = norm_for_label(P["diffSize"], s["diffSize"])
    v[P["predelay"]] = norm_for_value(P["predelay"], s["pre"])
    v[P["earlyAttack"]] = norm_for_value(P["earlyAttack"], round(s["eAtt"]))
    v[P["earlyTime"]] = norm_for_value(P["earlyTime"], s["eTime"])
    v[P["earlySlope"]] = norm_for_value(P["earlySlope"], min(20000, s["eSlope"]))
    v[P["envAttack"]] = norm_for_value(P["envAttack"], round(s["envAtt"]))
    v[P["envTime"]] = norm_for_value(P["envTime"], s["envTime"])
    v[P["envSlope"]] = norm_for_value(P["envSlope"], min(20000, s["envSlope"]))
    v[P["reverbSize"]] = norm_for_value(P["reverbSize"], s["size"])
    v[P["reverbTime"]] = norm_for_value(P["reverbTime"], s["rt"] if control is None else control, log=True)
    v[P["xoverFreq"]] = norm_for_value(P["xoverFreq"], s["xover"])
    v[P["lowMidBal"]] = norm_for_value(P["lowMidBal"], round(min(100, max(0, s["lowMid"]))))
    v[P["dampFreq"]] = norm_for_value(P["dampFreq"], min(20000, s["damp"]))
    v[P["dampFactor"]] = norm_for_step(P["dampFactor"], int(min(10, max(0, s["dampX"]))))
    v[P["earlyLevel"]] = norm_for_value(P["earlyLevel"], s["eLvl"])
    v[P["reverbLevel"]] = norm_for_value(P["reverbLevel"], s["rLvl"])
    v[P["width"]] = norm_for_label(P["width"], s["width"])
    v[P["filterType"]] = norm_for_label(P["filterType"], s["filter"])
    v[P["outFreq"]] = norm_for_value(P["outFreq"], min(20000, s["out"]))
    return [round(x, 6) for x in v]


# ---------------------------------------------------------------------------------------------
# decay calibration: Reverb Time control value for the decay a preset should have

CAL_MAX_RT = 15.0  # longer (endless) presets keep rt on the control
SR = 48000


def _band_t20(y, fc):
    """T20 (-5 to -25 dB) in an octave band around fc. The band has smooth (Gaussian) skirts:
    a brick-wall band rings and leaves a floor at about -40 dB that fakes long decays."""
    n = 1 << int(math.ceil(math.log2(len(y) * 2)))
    Y = np.fft.rfft(y, n, axis=0)
    f = np.fft.rfftfreq(n, 1.0 / SR)
    w = np.exp(-0.5 * (np.log2(np.maximum(f, 1.0) / fc) / 0.45) ** 2)
    b = np.fft.irfft(Y * w[:, None], n, axis=0)[:len(y)]
    e = np.cumsum((b ** 2).sum(1)[::-1])[::-1]
    db = 10 * np.log10(e / max(e[0], 1e-30) + 1e-30)
    i0, i1 = int(np.argmax(db < -5)), int(np.argmax(db < -25))
    if i1 <= i0 + 10:
        return float("nan")
    slope = np.polyfit(np.arange(i0, i1) / SR, db[i0:i1], 1)[0]
    return -60.0 / slope if slope < 0 else float("nan")


def measure_decay(s, control):
    """Mid-frequency decay (s) of the tail of space s with the control at `control` seconds."""
    v = values(s, control)
    v[P["earlyLevel"]] = norm_for_value(P["earlyLevel"], -96.0)  # tail only
    secs = max(3.0, 1.0 * max(s["rt"], control) + 2.0 + s["pre"] / 1000.0)
    fd, path = tempfile.mkstemp(suffix=".raw")
    os.close(fd)
    try:
        subprocess.run([RENDER, path, "%.2f" % secs] + ["p%d=%.6f" % (i, x) for i, x in enumerate(v)],
                       check=True, capture_output=True)
        y = np.fromfile(path, dtype=np.float32).reshape(-1, 2).astype(np.float64)
    finally:
        os.remove(path)
    return float(np.nanmean([_band_t20(y, 500.0), _band_t20(y, 1000.0)]))


def _cal_key(s):
    """Everything that changes the decay except the control itself."""
    v = values(s)
    v[P["reverbTime"]] = 0.0
    return hashlib.sha1(json.dumps([v, s["rt"]]).encode()).hexdigest()[:16]


def calibrate_control(s):
    """Control value (s) whose measured decay is s["rt"], never above s["rt"]."""
    target = s["rt"]
    meas = measure_decay(s, target)
    if not meas > target:  # already as short as wanted (or not measurable)
        return target, meas
    lo, hi = 0.0, target  # decay(lo) < target < decay(hi)
    c = target * target / meas
    for _ in range(12):
        c = min(max(c, 0.18), target)
        m = measure_decay(s, c)
        if abs(m / target - 1.0) < 0.01:
            break
        if m > target:
            hi = c
        else:
            lo = c
        nc = c * target / m  # decay is roughly proportional to the control
        c = nc if lo < nc < hi else 0.5 * (lo + hi)
    return round(c, 2), m


def control_values(calibrate):
    """Control value per preset (from the stored calibration; measured where it is out of date)."""
    cal = json.load(open(CAL)) if os.path.exists(CAL) else {}
    if calibrate and not os.path.exists(RENDER):
        sys.exit("--calibrate needs %s (cmake --build build --target feenx-render)" % os.path.relpath(RENDER, ROOT))
    out, stale, new = {}, [], {}
    for p in PRESETS:
        s = p["_s"]
        if s["rt"] <= 0 or s["rt"] > CAL_MAX_RT:
            continue
        key = _cal_key(s)
        e = cal.get(p["name"])
        if e is None or e["key"] != key:
            if not calibrate:
                stale.append(p["name"])
                continue
            c, m = calibrate_control(s)
            e = dict(key=key, decay=s["rt"], control=c, measured=round(m, 3))
            print("  %-22s decay %5.2f s -> control %5.2f s (measured %.2f s)" % (p["name"], s["rt"], c, m))
        new[p["name"]] = e
        out[p["name"]] = e["control"]
    if calibrate:
        with open(CAL, "w") as f:
            json.dump(new, f, indent=1, sort_keys=True)
            f.write("\n")
    if stale:
        print("WARNING: no decay calibration for %d presets (control = decay): %s\n"
              "         run with --calibrate" % (len(stale), ", ".join(stale)))
    return out


# ---------------------------------------------------------------------------------------------
# the set

# Width: wide presets use "More"; "Wide" makes the channels strongly opposite in phase
# (L/R correlation about -0.7), which thins the reverb out in mono.

# keyword menu order: spaces, uses, sizes
KEYWORDS = ["Essentials", "Halls", "Rooms", "Chambers", "Plates", "Ambience", "Churches", "Creative",
            "Vocals", "Drums", "Instruments", "Orchestral", "Post Production", "Small", "Medium", "Large"]

PRESETS = []


def size_keyword(s):
    """Small / Medium / Large within the kind of space (a small hall is still bigger than a big room)."""
    if s["room"]:
        a, b, x = 12, 20, s["size"]
    elif s["kind"] == "Hall":
        a, b, x = 30, 35, s["size"]
    elif s["kind"] == "Plate":
        a, b, x = 18, 24, s["size"]
    else:  # chambers: the decay tells more than the (small) size
        a, b, x = 2.0, 3.5, s["rt"]
    return "Small" if x < a else ("Medium" if x < b else "Large")


def add(name, keywords, s):
    kws = keywords + [size_keyword(s)]
    PRESETS.append(dict(name=name, group=name, keywords=kws, values=values(s), _s=s))


E = "Essentials"
R = dict(room=True)

# Halls
# the three standard halls
add("Small Hall",           [E, "Halls"],                            space("Hall", 28, 1.4, 14))
add("Medium Hall",          [E, "Halls"],                            space("Hall", 32, 2.1, 19))
add("Large Hall",           [E, "Halls"],                            space("Hall", 37, 2.7, 27, eLvl=-6))
add("Concert Hall",         [E, "Halls", "Orchestral"],             space("Hall", 34, 2.4, 23, eLvl=-5))
add("Grand Concert Hall",   ["Halls", "Orchestral"],                space("Hall", 40, 3.5, 31, eLvl=-7))
add("Recital Stage",        ["Halls", "Instruments", "Orchestral"], space("Hall", 26, 1.6, 14, tone="warm", eLvl=-3))
add("Chamber Music Hall",   ["Halls", "Orchestral", "Instruments"], space("Hall", 25, 1.2, 12, eLvl=-2.5))
add("Opera House",          ["Halls", "Orchestral", "Vocals"],      space("Hall", 33, 1.9, 22, tone="warm", eLvl=-3))
add("Scoring Stage",        ["Halls", "Orchestral", "Post Production"], space("Hall", 36, 2.0, 18, width="More", diff=75))
add("Dark Hall",            [E, "Halls"],                            space("Hall", 33, 2.6, 22, tone="dark"))
add("Bright Hall",          ["Halls", "Vocals"],                    space("Hall", 30, 2.0, 17, tone="bright"))
add("Warm Hall",            ["Halls", "Instruments"],               space("Hall", 31, 2.3, 20, tone="warm"))
add("Wide Hall",            ["Halls"],                              space("Hall", 34, 2.5, 21, width="More"))
add("Piano Hall",           [E, "Halls", "Instruments"],            space("Hall", 27, 1.75, 15, tone="warm", eLvl=-3))
add("String Hall",          ["Halls", "Orchestral", "Instruments"], space("Hall", 36, 2.8, 26, lowMid=30))
add("Brass Hall",           ["Halls", "Orchestral"],                space("Hall", 37, 2.2, 20, tone="dark", eLvl=-3))
add("Choir Hall",           ["Halls", "Vocals", "Orchestral"],      space("Hall", 38, 3.3, 29, envAtt=55))
add("Singer's Hall",        ["Halls", "Vocals"],                    space("Hall", 29, 1.9, 32, eLvl=-7, out=5000))
add("Small Concert Hall",   ["Halls", "Instruments"],               space("Hall", 24, 1.1, 13))
add("Theatre",              ["Halls", "Post Production"],           space("Hall", 26, 1.0, 12, tone="warm", eLvl=-2))
add("Auditorium",           ["Halls", "Post Production"],           space("Hall", 30, 1.5, 16, diff=50))
add("Ballroom",             ["Halls", "Instruments"],               space("Hall", 30, 1.85, 15, eLvl=-3, diff=55))
add("Arena",                ["Halls", "Drums", "Post Production"],  space("Hall", 40, 4.2, 44, eLvl=-2, diff=30, eTime=140))
add("Long Hall Tail",       ["Halls", "Creative"],                  space("Hall", 40, 6.5, 40, eLvl=-12))
add("Drum Hall",            ["Halls", "Drums"],                     space("Hall", 28, 1.1, 8, eLvl=-2, xover=300, lowMid=50))

# Rooms: early reflections up front, a quiet tail behind them
add("Studio Room",          [E, "Rooms", "Instruments"],            space("Hall", 20, 1.1, 3, rLvl=-9, **R))
add("Open Live Room",       ["Rooms", "Drums", "Instruments"],      space("Hall", 16, 1.3, 2, rLvl=-6, **R))
add("Drum Room",            [E, "Rooms", "Drums"],                  space("Chamber", 12, 0.9, 0, rLvl=-6, lowMid=62, **R))
add("Big Drum Room",        ["Rooms", "Drums"],                     space("Hall", 20, 1.5, 3, rLvl=-5.5, **R))
add("Tracking Room",        ["Rooms", "Instruments", "Vocals"],     space("Hall", 14, 1.2, 2, rLvl=-8.5, out=4750, **R))
add("Wood Room",            ["Rooms", "Instruments"],               space("Chamber", 13, 1.1, 3, tone="warm", rLvl=-7, **R))
add("Stone Room",           ["Rooms"],                              space("Chamber", 15, 1.7, 4, tone="bright", rLvl=-6, **R))
add("Bright Room",          ["Rooms", "Drums"],                     space("Hall", 11, 0.9, 1, tone="bright", rLvl=-7, **R))
add("Dark Room",            ["Rooms"],                              space("Hall", 13, 1.1, 2, tone="dark", rLvl=-7, **R))
add("Vocal Booth",          ["Rooms", "Vocals", "Post Production"], space("Plate", 6, 0, 0, rLvl=-10, eTime=45, envTime=50, diff=90, **R))
add("Drum Booth",           ["Rooms", "Drums"],                     space("Plate", 8, 0, 2, rLvl=-8, eTime=60, envTime=70, **R))
add("Rehearsal Room",       ["Rooms", "Instruments"],               space("Chamber", 16, 1.25, 2, rLvl=-7, diff=75, **R))
add("Loft",                 ["Rooms", "Instruments"],               space("Hall", 21, 1.66, 5, tone="warm", rLvl=-5, **R))
add("Garage",               ["Rooms", "Drums", "Post Production"],  space("Chamber", 10, 1.5, 1, tone="bright", rLvl=-5, **R))
add("Living Room",          ["Rooms", "Post Production"],           space("Hall", 9, 0.7, 0, tone="warm", rLvl=-10, **R))
add("Classroom",            ["Rooms", "Post Production"],           space("Chamber", 14, 1.0, 1, rLvl=-8, **R))
add("Club Stage",           ["Rooms", "Vocals", "Drums"],           space("Hall", 24, 1.4, 8, rLvl=-4.5, diff=65, **R))

# Chambers: small, dense rooms with long decays
add("Wood Chamber",         [E, "Chambers", "Instruments"],         space("Chamber", 14, 2.6, 7, tone="warm"))
add("Stone Chamber",        ["Chambers"],                           space("Chamber", 15, 3.85, 12, diff=100, rLvl=-1))
add("Echo Cellar",          ["Chambers", "Vocals"],                 space("Chamber", 15, 4.2, 14, diff=100, eLvl=-7))
add("Tiled Chamber",        ["Chambers", "Drums"],                  space("Chamber", 12, 2.6, 7, tone="bright"))
add("Concrete Chamber",     ["Chambers", "Drums"],                  space("Chamber", 17, 4.35, 11, diff=100, xover=150))
add("Basement Chamber",     ["Chambers"],                           space("Chamber", 14, 2.0, 7, tone="dark"))
add("Vocal Chamber",        ["Chambers", "Vocals"],                 space("Chamber", 15, 3.2, 16, eLvl=-7, out=5000))
add("Drum Chamber",         ["Chambers", "Drums"],                  space("Chamber", 12, 1.3, 7, eLvl=-3))
add("Warm Chamber",         ["Chambers", "Instruments"],            space("Chamber", 16, 3.5, 12, tone="warm"))
add("Bright Chamber",       ["Chambers", "Vocals"],                 space("Chamber", 15, 3.0, 11, tone="bright"))
add("Large Chamber Bloom",  ["Chambers", "Orchestral"],             space("Chamber", 28, 5.7, 22, envAtt=62, eLvl=-6, diff=36))
add("Small Chamber",        ["Chambers"],                           space("Chamber", 12, 1.25, 7))
add("Stairwell",            ["Chambers", "Post Production"],        space("Chamber", 15, 2.8, 2, tone="bright", diff=60, eLvl=-1.0))
add("Tunnel",               ["Chambers", "Post Production", "Creative"], space("Chamber", 38, 6.2, 27, diff=25, eTime=120, eLvl=-2.0))

# Plates
add("Vocal Plate",          [E, "Plates", "Vocals"],                space("Plate", 22, 2.06, 12, eLvl=-3, rLvl=-3))
add("Lead Vocal Plate",     ["Plates", "Vocals"],                   space("Plate", 23, 2.4, 17))
add("Backing Vocal Plate",  ["Plates", "Vocals"],                   space("Plate", 16, 1.6, 10, width="More", eLvl=-5))
add("Bright Plate",         [E, "Plates"],                          space("Plate", 16, 1.7, 8, tone="bright", eLvl=-5))
add("Dark Plate",           ["Plates"],                             space("Plate", 21, 2.06, 11, tone="dark"))
add("Warm Plate",           ["Plates", "Instruments"],              space("Plate", 20, 1.9, 10, tone="warm"))
add("Snare Plate",          [E, "Plates", "Drums"],                 space("Plate", 12, 1.15, 8, xover=500, lowMid=70))
add("Short Plate",          ["Plates", "Drums", "Instruments"],     space("Plate", 12, 0.9, 8))
add("Long Plate",           ["Plates", "Creative"],                 space("Plate", 34, 3.85, 14))
add("Thin Plate",           ["Plates", "Vocals"],                   space("Plate", 12, 1.4, 8, filter="High-pass 6", out=350))
add("Heavy Plate",          ["Plates", "Drums"],                    space("Plate", 34, 2.7, 10, tone="warm", lowMid=44))
add("Wide Plate",           ["Plates"],                             space("Plate", 23, 2.06, 11, width="More"))
add("Guitar Plate",         ["Plates", "Instruments"],              space("Plate", 16, 1.5, 10, out=3500))
add("Keys Plate",           ["Plates", "Instruments"],              space("Plate", 23, 2.4, 11, tone="warm"))
add("Smooth Plate",         ["Plates", "Vocals"],                   space("Plate", 26, 2.7, 14, envAtt=55, eLvl=-12))
add("Sizzle Plate",         ["Plates", "Drums"],                    space("Plate", 16, 1.6, 2, tone="bright", filter="High-pass 6", out=600))

# Ambience: early reflections, little or no tail
add("Small Ambience",       [E, "Ambience"],                        space("Hall", 8, 0, 2, rLvl=-8, **R))
add("Medium Ambience",      ["Ambience"],                           space("Hall", 16, 0, 6, rLvl=-6, diff=60, **R))
add("Large Ambience",       ["Ambience"],                           space("Hall", 24, 0.75, 4, rLvl=-7, **R))
add("Wide Ambience",        ["Ambience"],                           space("Hall", 16, 0.7, 2, rLvl=-8, width="More", **R))
add("Air",                  ["Ambience", "Vocals"],                 space("Plate", 8, 0.6, 0, tone="bright", eLvl=-2.0, rLvl=-8, **R))
add("Drum Ambience",        ["Ambience", "Drums"],                  space("Chamber", 10, 0, 0, rLvl=-7, lowMid=62, **R))
add("Vocal Ambience",       ["Ambience", "Vocals"],                 space("Hall", 12, 0.6, 6, eLvl=-1.0, rLvl=-8, **R))
add("Acoustic Ambience",    ["Ambience", "Instruments"],            space("Chamber", 14, 0.72, 3, tone="warm", rLvl=-8, **R))
add("Close Ambience",       ["Ambience", "Post Production"],        space("Chamber", 5, 0, 0, rLvl=-12, eTime=30, envTime=40, **R))
add("Dark Ambience",        ["Ambience"],                           space("Hall", 14, 0, 2, tone="dark", rLvl=-8, **R))

# Churches: big, little diffusion, long early pattern
add("Cathedral",            [E, "Churches", "Orchestral"],          space("Hall", 40, 3.5, 30, tone="warm", eLvl=-8, diff=30, eTime=110))
add("Village Church",       ["Churches", "Vocals"],                 space("Hall", 26, 2.9, 22, eLvl=-6, diff=30))
add("Chapel",               ["Churches", "Vocals", "Instruments"],  space("Chamber", 22, 2.4, 18, eLvl=-5, diff=40))
add("Stone Abbey",          ["Churches", "Orchestral"],             space("Hall", 38, 3.3, 28, tone="bright", eLvl=-7, diff=25))
add("Crypt",                ["Churches", "Post Production"],        space("Chamber", 14, 2.2, 8, tone="dark", eLvl=-2.0, diff=40))
add("Basilica",             ["Churches", "Orchestral", "Vocals"],   space("Hall", 40, 4.5, 35, eLvl=-9, diff=35, eTime=130))
add("Cloister",             ["Churches", "Post Production"],        space("Chamber", 24, 2.0, 12, diff=30, eLvl=-2.0))
add("Organ Church",         ["Churches", "Instruments"],            space("Hall", 36, 3.6, 26, lowMid=28, tone="warm", diff=28))

# Post production: everyday places for dialogue and effects
add("Small Office",         ["Post Production", "Rooms"],           space("Chamber", 10, 0.6, 1, tone="warm", rLvl=-9, diff=40, **R))
add("Hallway",              ["Post Production", "Rooms"],           space("Chamber", 12, 1.2, 0, rLvl=-6, diff=30, eTime=120, **R))
add("Bathroom",             ["Post Production", "Rooms"],           space("Chamber", 7, 1.6, 0, tone="bright", rLvl=-6, diff=90, **R))
add("Kitchen",              ["Post Production", "Rooms"],           space("Chamber", 8, 1.0, 0, tone="bright", rLvl=-8, **R))
add("Car Interior",         ["Post Production", "Ambience"],        space("Chamber", 5, 0, 0, eLvl=-1.0, rLvl=-6, diff=10, eTime=40, envTime=50, out=1800, **R))
add("Phone Booth",          ["Post Production", "Ambience"],        space("Chamber", 4, 0, 0, rLvl=-10, eTime=30, envTime=45, **R))
add("Corridor",             ["Post Production", "Rooms"],           space("Hall", 18, 1.8, 0, rLvl=-5, diff=20, eTime=150, **R))
add("Warehouse",            ["Post Production", "Halls"],           space("Hall", 30, 3.6, 6, rLvl=-5, diff=10, eTime=130, **R))
add("Parking Garage",       ["Post Production", "Chambers"],        space("Chamber", 34, 3.2, 4, tone="bright", rLvl=-4, diff=20, **R))
add("Gymnasium",            ["Post Production", "Halls"],           space("Hall", 30, 2.6, 6, tone="bright", rLvl=-4, diff=40, **R))
add("Courtroom",            ["Post Production", "Rooms"],           space("Hall", 18, 1.3, 4, tone="warm", rLvl=-6, **R))
add("Large Lobby",          ["Post Production", "Halls"],           space("Hall", 26, 2.0, 6, tone="bright", rLvl=-4, **R))

# Creative
add("Infinite Pad",         ["Creative"],                           space("Hall", 40, 60.3, 60, tone="dark", eLvl=-30, envAtt=80))
add("Frozen Space",         ["Creative"],                           space("Plate", 40, 199, 0, eLvl=-40, envAtt=70))
add("Slow Swell",           ["Creative", "Vocals"],                 space("Hall", 36, 4, 80, envAtt=95, eAtt=95, eLvl=-12))
add("Gated Snare",          ["Creative", "Drums"],                  space("Plate", 16, 0, 0, eLvl=-2.0, rLvl=0.0, envTime=120, envAtt=60))
add("Gated Room",           ["Creative", "Drums"],                  space("Chamber", 14, 0, 0, eLvl=0.0, rLvl=0.0, envTime=90, envAtt=55))
add("Burst",                ["Creative", "Drums"],                  space("Hall", 20, 0, 10, eLvl=-6, rLvl=0.0, envTime=200, envAtt=85))
add("Huge Space",           ["Creative", "Halls"],                  space("Hall", 40, 11, 70, eLvl=-8, width="More"))
add("Echo Space",           ["Creative"],                           space("Hall", 30, 3.5, 300, eLvl=-3))
add("Lo-Fi Plate",          ["Creative", "Plates"],                 space("Plate", 18, 1.8, 10, filter="Low-pass 12", out=2600, eLvl=-3.0, rLvl=0.0))
add("Radio Verb",           ["Creative", "Post Production"],        space("Chamber", 12, 1.2, 4, filter="High-pass 12", out=900))
add("Thin Wash",            ["Creative"],                           space("Hall", 30, 3, 20, filter="High-pass 12", out=450, width="More"))
add("Dark Drone",           ["Creative"],                           space("Hall", 40, 25, 40, tone="dark", eLvl=-20, filter="Low-pass 12", out=1800))
add("Bloom",                ["Creative", "Instruments"],            space("Chamber", 26, 4, 20, envAtt=78, eLvl=-14, diffSize="x3.00"))
add("Glass Box",            ["Creative"],                           space("Plate", 6, 1.5, 0, tone="bright", diff=30, eLvl=0.0))
add("Metal Can",            ["Creative", "Post Production"],        space("Plate", 4, 0.6, 0, diff=20, eLvl=0.0, rLvl=-4, eTime=11))

DEFAULT = "Concert Hall"


def write(calibrate=False):
    controls = control_values(calibrate)
    for p in PRESETS:
        p["values"] = values(p["_s"], controls.get(p["name"]))
    names = [p["name"] for p in PRESETS]
    dup = {n for n in names if names.count(n) > 1}
    assert not dup, "duplicate names: %s" % dup
    for p in PRESETS:
        for k in p["keywords"]:
            assert k in KEYWORDS, (p["name"], k)
    out = dict(keywords=KEYWORDS, default=DEFAULT,
               presets=[{k: v for k, v in p.items() if not k.startswith("_")} for p in PRESETS])
    with open(OUT, "w") as f:
        json.dump(out, f, indent=1)
        f.write("\n")
    print("wrote %d presets, %d keywords -> %s" % (len(PRESETS), len(KEYWORDS), os.path.relpath(OUT, ROOT)))
    write_defaults()


def write_defaults():
    """The plugin's parameter defaults (src/dsp/Params.cpp) are the values of the default preset."""
    path = os.path.join(ROOT, "src", "dsp", "Params.cpp")
    src = open(path).read()
    vals = next(p["values"] for p in PRESETS if p["name"] == DEFAULT)
    count = [0]

    def repl(m):
        i = NAMES.index(m.group(2))
        count[0] += 1
        return m.group(1) + repr(float(vals[i])) + "f" + m.group(3)

    new = re.sub(r'(\{ "(\w+)",\s*"[^"]*",\s*"[^"]*",\s*)[0-9.e-]+f( \},)', repl, src)
    assert count[0] == len(NAMES), count[0]
    if new != src:
        open(path, "w").write(new)
        print("parameter defaults in src/dsp/Params.cpp set to \"%s\"" % DEFAULT)


if __name__ == "__main__":
    write("--calibrate" in sys.argv)
