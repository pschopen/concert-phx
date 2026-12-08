# Concert-PHX engine

How the reverb engine works. The engine is plain C++ in `src/dsp` (no framework); the plugin, the
offline renderer `feenx-render` and the snapshot / test tool all use the same code.

## Signal flow

```
in -> latency (32 smp @ 44.1/48 k) -> predelay
   -> diffuser per side: fixed offset + N Schroeder allpasses
        Plate 4 x g=0.50, Chamber 3 x g=0.45, Hall 2 x g=0.40 (x Diffusion)
   -> Early reflections: 8 same-side + 5 cross taps per side, positions floor(f * EarlyTime),
        gains from 5 anchor tables (constant energy), one-pole per tap (Early Slope)
   -> Envelope: 7 taps per side into a ring of 10 segments
        S0->S6->S3->S9->S2->S5->S1->S8->S4->S7->(-)S0
   -> every segment: allpass at the segment input (own length 32 + k*m), coefficient
        modulated by a slow random triangle and scaled by a level gate (see below)
        output taps read the line (all types), the allpass output (Chamber, Plate)
        or the allpass line (Plate); the transition reads the allpass output
   -> transition: Low-Mid shelf at Xover, damping one-pole (cutoff Fc + w*(20k-Fc),
        three transition groups switched by Damping Factor), uniform per-pass gain
   -> Early Level / Reverb Level -> Width rotation -> output filter
   -> 5-band EQ (low shelf, 3 bells, high shelf; bypassed while flat).
      Output filter + 5 bands form one EQ in the GUI and are stored together in presets;
      the EQ switch bypasses all of it (cut filter included)
      (factory presets: their output filter, bands flat)
   -> equal-power Mix
```

Early and Envelope Time are converted at a fixed 48 kHz at every sample rate. The delay
network is not a scaled copy of the 48 kHz one at other rates: diffuser allpasses, segment
taps, allpass lengths and transitions are rounded individually, so the engine carries
native tables for 44.1 kHz and 96 kHz (`src/dsp/ModelDataRate.cpp`); 88.2 / 176.4 kHz use
the 44.1 kHz tables x2, 192 kHz the 96 kHz tables x2, other rates scale the 48 kHz model.

## Wet-input DC blocker and its silence logic

The wet path starts with a first-order DC blocker `(1 - z^-1) / (1 - R z^-1)`,
`R = exp(-2 pi fc / fs)`, with fc = **140 Hz (Plate), 85 Hz (Chamber), 10 Hz (Hall)**
at every sample rate; the dry signal is not filtered. The same coefficient scales the
wet input: early reflections by `R_type(fs) / R_hall(48 kHz)`, the ring entries by
`R_type(fs) / R_type(48 kHz)`.

Processing runs in blocks of 32 samples (64 at 88.2 / 96 kHz, i.e. the latency), and the
filter is skipped in blocks considered silent: per channel, the last output sample of each
block feeds an envelope that falls 6 dB per block; the next block is filtered when the
envelope is at or above -95 dBFS. A skipped block passes the input unchanged and the filter
state follows the input. Isolated impulses in silence therefore never see the filter, while
real material always does.

## Tank modulation, level gate and quantised Reverb Time

The segment allpasses are true allpasses (`a = b`) whose coefficient moves over time:

```
g_s(t) = g0_type * (1 + sigma_s * A_type * m(t)) * M(t)
g0: Plate -0.450, Chamber +0.401, Hall +0.2801      A: Plate 0.0294, Chamber 0.078, Hall 0.149
sigma = +1 for segments 0-4, -1 for segments 5-9
```

- `m(t)` is a triangle between +1 and -1: +1 is held for 0.105 s after processing starts,
  then every ramp (including the first) takes a random 1.0 - 1.3 s. The plugin seeds the
  generator from the wall clock; the offline renderer uses the mean, so its renders are
  reproducible.
- `M(t) = idle + (1 - idle) u(t)` is a level gate (idle: Plate 0.85, Chamber 0.70, Hall 0.10).
  Detector: `L + R` before the predelay, per 32-sample block (64 at 88.2 / 96 kHz)
  `env = 0.04506 env + 0.95494 max|s|`, trigger at `env >= 0.125`. A trigger starts a linear
  50 ms attack; release `u = clip((t0 - tau) / D, 0, 1)` with `D = max(Dn, 0.2535 s)`,
  `t0 = min(1.2 Dn, Dn + 0.5 s)`, `Dn = 0.3280 * RT[s] * size[m] / 21`.
- The DSP uses the Reverb Time parameter rounded to 127 levels (`round(p * 126) / 126`) and
  the continuous curve behind the display (`src/dsp/RtCurve.inc`).
- The transition reads the allpass output; the allpass sits at the segment input
  (`v = x + g v[n-M]`, `y = v[n-M] - g v`).

## Damping and Low-Mid shelf

Damping: one-pole lowpass per transition, cutoff `Fc + w (fs/2 - Fc)`; group A (2->5, 6->3)
always at `Fc`, group C opens below Damping Factor 5 (w = 0.1 / 0.4 / 0.6 / 0.8 for steps
1 - 4), group B above it (w = 0.15 / 0.25 / 0.40 / 0.75 for steps 6 - 9), steps 10 / 5 leave
the opened group undamped. The Low-Mid shelf loss per pass is linear around the centre
(about 0.0051 neper per Balance step).

## Plate allpass-output taps

Each Plate segment has four allpass-output taps `y = -a x + (1 - a b) v[n - M]`.

## Heard decay

The Reverb Time control means the decay of a 25 m room; larger rooms ring longer, smaller
ones shorter (roughly control x size / 25 m). The plugin shows the decay you actually hear
under the Reverb Time knob, estimated from `src/dsp/DecayTable.inc`, which
`tools/gen_decaytable.py` measures with `feenx-render`. The factory presets are calibrated the
same way (`tools/presets/make_presets.py --calibrate`).

## Generated tables

`src/dsp/*.inc` and `src/dsp/ModelData*.cpp` hold the model data of the engine (delay
structure, allpass coefficients, loss and gain calibration, parameter steps). They are part of
the source; edit them only together with a listening and measurement check.

## Tools in this repository

- `tools/render/` - `feenx-render`, an offline renderer of the engine (impulse responses, files).
- `tools/presets/make_presets.py` - factory preset generator (see README).
- `tools/gen_decaytable.py` - heard-decay table.
- `tools/snapshot/` - renders the editor to PNG files and runs the preset, import and EQ tests.
