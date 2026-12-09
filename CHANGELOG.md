# Changelog

## 0.1.1-beta

- **EQ display**: where the response falls below (or rises above) the scale, the curve now leaves the graph instead of
  running flat along its edge.
- **Knobs**: after a drag the mouse cursor reappears exactly where it was grabbed, on all systems (on Linux it used to
  come back somewhere else).

## 0.1.0-beta

First public release.

- **Reverb engine** with Plate, Chamber and Hall types: diffusion and diffuser size, room size 4 - 40 m, reverb time
  from no tail (gated sounds) to almost endless, attack envelope and early reflections with their own attack, time
  and slope, crossover with low-mid balance, damping frequency and amount, width. Stereo, mono-to-stereo and mono,
  44.1 - 192 kHz.
- **Heard decay under the Reverb Time knob**: a second value (e.g. "≈ 2.39 s") shows how long the tail really decays
  with the current Size and Reverb Type, as the control means the decay of a 25 m room.
- **EQ of the reverb signal**: low- or high-pass cut filter (6 or 12 dB per octave) and five bands (low shelf, three
  bells, high shelf), edited in the display over the live spectrum. The EQ switch bypasses all of it; editing a point
  or choosing a filter type switches it on. Presets store the whole EQ.
- **117 factory presets** under 16 keywords (Essentials, Halls, Rooms, Chambers, Plates, Ambience, Churches,
  Creative, Vocals, Drums, Instruments, Orchestral, Post Production, Small, Medium, Large), generated from room
  descriptions by `tools/presets/make_presets.py`; their reverb time is the decay you hear. Default preset: Concert
  Hall; standard halls Small / Medium / Large Hall decay in 1.4 / 2.1 / 2.7 s.
- **Import of PhoenixVerb user presets** (STORE -> Import, experimental): same parameters and steps; their keywords
  are kept and the keyword PhoenixVerb is added.
- **User interface** in the "cards" design of the Concert family: three rounded cards on a near-black background with
  a green accent. Header with the preset pill (keyword chip, name, favourite star, previous / next, search),
  Store | Reload | Compare and a gear for the settings; main card with Predelay, a large Reverb Time, Size, Early,
  Reverb, Mix and the meters; pages Attack / Tail / Early / EQ on one five-column grid, with the EQ page open by
  default. Envelope and early reflections drawn on a fixed 0 - 250 ms time axis, a Decay Balance display on the Tail
  page, segmented switches for Reverb Type, knobs with their value inside.
- **Workflow**: user presets with keywords, favourites, search, compare and reload, typed values, tooltips, mix that
  stays when presets change, freely resizable window (75 - 300 %, 100 / 150 / 200 % in the settings; the size is
  saved with the project).
- **Platforms**: macOS installer with Audio Unit, VST3 and standalone app (universal: Apple Silicon and Intel);
  Windows installer (VST3, standalone; also as zip) and Linux archive (VST3, LV2, standalone).
