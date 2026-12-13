# Ultra Tropic — Design Spec

Version 1 design, co-designed with the owner on 2026-12-12. This document
is the build contract. Behavioural details marked "owner decision" were
explicitly approved during the design session. Defaults left to the
builder are marked as such and are tunable after ear testing.

## Identity

- Module name (spoken): **Ultra Tropic**
- Plugin slug: `UltraTropic` (no spaces — invalid slugs reject the whole plugin)
- Brand: Warrior Audio Labs (plugin.json brand/author fields at build —
  owner reminder 2026-12-12)
- Family: sits beside Tropic Step and Tropic Raine. A generative,
  pattern-based arpeggiator with fully accessible RackAccess operation.
- Tags: Sequencer, Arpeggiator, Utility

## Purpose in one paragraph

Ultra Tropic is a clock-driven arpeggiator with two pitch sources and
two pattern engines. It can generate its own note patterns from a root
and scale — in characters from psychedelic through dub, dubstep,
garage and reggae, using Euclidean and Turing generation methods — or
it can arpeggiate notes supplied by a sequencer, keyboard module, or
MIDI controller. Patterns run over a decidable length of 1 to 4 bars.
It outputs volt-per-octave pitch, gate, velocity, an end-of-pattern
trigger, and a clock. It is designed first for a blind VoiceOver and
RackAccess live performer: every control is a standard Rack widget with
a clear spoken name, functional groups are contiguous in panel layout
and tab order, and a tabbable status field speaks the playing position
at all times.

## Terms

- **Pitch source**: where the notes come from — Generated (Root + Scale
  inside the module) or Input (CV pitch / MIDI notes held).
- **Pattern engine**: Stored (a full pattern is generated, replayed,
  then varied per cycle) or Live (each step decided as it plays).
  Selectable in the context menu. Owner decision.
- **Shape**: how the pattern traverses the available pitches and steps.
- **Character**: a bundle of generation defaults (density, probability,
  swing bias, gate tendency, mutation character). Characters set
  starting values; knobs and CV override them at all times.
- **Step**: one arpeggio position. Steps per bar follow the division.
- **Pool**: the ordered set of pitches the pattern cycles through at
  any moment (generated scale notes across the octave range, or the
  currently held input notes, lowest to highest).

## Pitch sources and modes

### Pitch Source selector (panel, default Auto)

Owner decision: three-way selector — **Auto, Generated, Input**.

- **Auto** (default): presence-detected, switching at step boundaries
  with the pattern position uninterrupted:
  - Pitch CV cable connected → Input behaviour with those notes.
    A monophonic (1-channel) pitch cable supplies a single root note,
    expanded through the scale and octave range (see below).
  - MIDI notes currently held → Input behaviour with the held notes.
  - Neither present → Generated behaviour (Root + Scale).
  - A gate patched into Gate in alone does not count as pitch material.
  - In Auto the module never rests merely for lack of input; rests come
    only from Probability/Density inside the pattern.
- **Generated**: always Root + Scale material; input pitches ignored.
- **Input**: only ever uses input pitches; with nothing present, the
  module produces no notes (gates rest while transport runs).

### Generated material

- **Root**: snapped 12-position selector (C to B), default C. No CV
  (owner decision). Spoken by note name.
- **Scale**: the Quant8 scale list reused wholesale (owner decision
  2026-12-12): the 27 factory scales in Quant8 order (Chromatic,
  Major, Natural Minor, Harmonic Minor, Melodic Minor, Dorian,
  Mixolydian, Major Pentatonic, Minor Pentatonic, Whole Tone, Blues,
  Just Major, Pythagorean, Quarter-Comma Meantone, Hijaz, Rast,
  Bayati, Persian, Hirajoshi, Insen, Pelog, Slendro, 19-EDO, 24-EDO,
  31-EDO, Bohlen–Pierce, Colundi) **including the Quant8 Custom
  Scala slot**, via a frozen copy of the Quant8 scale engine in this
  project's sources. The module has one custom slot; its degrees are
  stored in patch JSON, so custom scales are cross-machine safe.
  Default scale: Minor.
- Generated pool: scale degrees from the root, across **Octave Range**
  octaves. Microtonal scales generate microtonal arpeggios (intended —
  it suits the psychedelic characters). Absolute-pitch scales are
  treated as relative degree offsets from the root in generated mode.

### Input material

- **CV Pitch in**: polyphonic cable channels present are the notes,
  lowest to highest. The set is re-read every step, so chord changes
  take effect from the next step. A single channel acts as a root and
  the pool expands through the scale and octave range from that note.
- **MIDI in**: one device chosen in the context menu, channel selector
  defaulting to Omni (any channel). Held notes tracked from note-on /
  note-off. Note-off removes the note from the pool from the next step.
- Pool size changes are handled by wrapping or bouncing the pattern
  index into the new pool size (no step is skipped or repeated beyond
  the shape’s own logic).

## Pattern engines

Selectable in the context menu (owner decision): **Stored** or **Live**.
Default: Stored.

### Stored engine

- On module load, on Regenerate, and at cycle boundaries (see
  Mutation), the module generates a complete pattern of
  length-in-bars × steps-per-bar steps. Each stored step holds: pool
  pitch index (or generated pitch in volts), gate on/off (density),
  velocity, and tie state.
- The pattern plays back exactly as stored for its full length.
- **Mutation** (0–100%, default per character): at each cycle
  boundary, that percentage of steps is varied (pitch, gate, velocity
  re-decided); the rest carry over unchanged. 0% repeats exactly,
  100% fully regenerates each cycle.
- **Regenerate button** (panel) and **Regenerate trigger input**
  (gate/pulse jack) force immediate regeneration from the next step,
  using current character, density, shape and settings. Owner
  decision: front-panel controls, builder’s recommendation accepted.
- **Lock switch** (panel): while locked, neither cycle renewal nor
  Regenerate alters the stored pattern. It plays exactly as held.
- Changing Length applies at the next bar boundary and regenerates
  (owner decision), unless locked, in which case deferred until
  unlocked or applied by truncation/extension at the boundary —
  builder detail, must be announced in the status field text.
- **Pattern Shift** (transplanted from DSQ/MSQ, owner request
  2026-12-12): a panel switch plus a Pattern Shift Bars knob
  (1–64 bars, default 4, no CV — consistent with DSQ/MSQ). When on
  and not locked, the pattern fully regenerates every N bars,
  overriding Mutation at that boundary. Bar counting follows the
  current step division (steps per bar is not fixed at 16 here).

### Live engine

- No stored pattern. Each step is decided as it arrives from shape,
  character defaults, Density (as a bias), Probability, Randomness
  and Mutation-as-variation.
- Pattern Shift (when on, not locked) reseeds the algorithmic state
  at each N-bar boundary — for example the Turing register and the
  side-to-side traversal phase — instead of regenerating a stored
  pattern.
- Forward behaves as Up and Backward as Down in Live mode (owner
  decision recorded 2026-12-12).

### Shared generation parameters

- **Density** (0–100%, manual knob + CV): proportion of pattern steps
  that contain notes at generation time. In Live mode it is a
  per-step bias. With the Euclidean character it sets the fill count
  spread evenly across the bar. Owner decision.
- **Probability** (0–100% + CV): per-step chance a filled step
  actually sounds. A failed step rests: no gate, pitch output holds
  its previous value, position still advances. Owner decision.
- **Randomness** (0–100% + CV): deviation amount. 0% follows the
  shape faithfully; higher values replace or displace generated pitch
  choices (stored: at generation; live: per step; input mode: steps
  may jump to other pool notes).
- **Swing** (0–75% + CV, default 0%): delays every second step in the
  bar by that proportion of a step. Ignored on triplet divisions.
  Owner decision.

## Shapes (8, owner decision)

One selector, with CV input. Definitions are exact:

1. **Up** — pool indices ascend 0, 1, 2 … n−1, repeat.
2. **Down** — pool indices descend n−1 … 0, repeat.
3. **Up-Down** — ping-pong 0 … n−1 … 0, endpoints played once per turn.
4. **Down-Up** — ping-pong starting at the top: n−1 … 0 … n−1.
5. **Random** — each step takes a uniformly random pool index.
6. **Forward** — stored pattern plays step 1, 2, 3 … in order.
   (Live: alias of Up.)
7. **Backward** — stored pattern plays in reverse order, last step
   first. (Live: alias of Down.)
8. **Side to Side** — alternates extremes working inward:
   0, n−1, 1, n−2, 2, n−3 … until the pool meets in the middle, then
   restarts from the extremes. Owner-approved recommendation.

In Stored mode, shapes 1–5 and 8 govern how pool indices are assigned
to stored steps at generation (and how live input-mode steps walk the
pool); Forward/Backward govern playback order of the stored steps.

## Characters (8, owner decision)

One selector, **no CV** (owner decision). Selecting a character loads
generation defaults; knobs/CV override immediately. Each character
also names one factory preset.

| Character | Density | Probability | Swing bias | Mutation | Character notes |
|---|---|---|---|---|---|
| Neutral | 75% | 100% | 0% | 35% | No bias; sensible starting point |
| Psychedelic | 85% | 90% | 10% | 65% | High mutation, wandering pitches, Randomness bias high |
| Dub | 55% | 85% | 25% | 30% | Space and echo; sparser, laid-back offbeats |
| Dubstep | 45% | 95% | 0% | 40% | Half-time spacing; accents on long gaps |
| Garage | 80% | 92% | 35% | 45% | Shuffled 16ths; offbeat emphasis |
| Reggae | 60% | 88% | 30% | 30% | Laid-back pulse, bubble-shuffle tendency |
| Euclidean | 62% | 100% | 0% | 25% | Rhythm fills spread evenly per bar (Density = fill count) |
| Turing | 70% | 95% | 5% | 55% | Pitch evolves by a shifting register: each renewal shifts the pitch sequence and feeds new values at the Randomness rate |

Defaults are builder starting points, tunable after ear testing.
Character accents shape per-step velocity (below).

## Length, division, tempo, swing — timing

- **Length**: 1–4 bars, default 1 bar, knob + CV (quantised to whole
  bars). Changes apply at the next bar boundary (owner decision).
- **Step division** (knob + quantised CV), 7 options: Quarter,
  Eighth, Eighth Triplet, Sixteenth, Sixteenth Triplet, Thirty-second,
  Thirty-second Triplet. Steps per bar: 4, 8, 12, 16, 24, 32, 48.
  Four bars at thirty-seconds = 128 stored steps (builder must keep
  the stored pattern allocation at the maximum 192 steps to be safe
  across divisions, or cap generation allocation dynamically).
- **Tempo**: internal clock 30–300 BPM knob, spoken in BPM, plus a
  Tempo CV input (0–10 V adds 0–150 BPM, clamped 30–300, effective
  BPM spoken when CV is patched, per suite convention). Default 120.
- **Clock precedence** (owner decision): a patched Clock input always
  wins over the internal tempo and over Gate-in stepping. Gate in
  advances one step per pulse only when no clock is patched.
- **Measured tempo**: when an external clock is patched, the suite
  tempo rule applies to any tempo display (first edge time-only,
  30–300 clamp, validity window 2× last interval, unpatch clears).

## Transport: Run, Reset, Panic

- **Run switch** (panel) and **Run input** (gate, high = running):
  either starts the transport; movement stops when both are off
  (builder detail: run = switch OR input, the usual suite pattern).
  Stopping **holds pattern position**; resuming continues in place
  (owner decision).
- **Reset input** and **Reset button** (panel, momentary): pattern
  position returns to step 1 of bar 1 on the next clock step. Does
  not regenerate, unlock, or change any setting. Owner decision.
- **Panic button** (panel) and **MIDI CC 123** (All Notes Off) on the
  MIDI input: gate output low immediately, velocity output 0 V,
  held MIDI notes forgotten, stepping halted until Run is actuated
  again. No settings, patterns or modes change. Owner decision.
- **Tie/legato switch**: when on, consecutive sounding steps merge
  into one continuous gate (pitch changes underneath, no retrigger);
  a rest or probability miss breaks the tie.
- **Gate Length knob** (1–100% of a step, default 50%): gate pulse
  width for non-tied steps.

## Outputs

- **Pitch out**: mono volt-per-octave in single-note mode. In chord
  mode, polyphonic — one channel per chord tone (builder detail:
  channel count follows the current chord size, maximum 16).
- **Gate out**: mono gate. In chord mode one gate drives all chord
  tones together.
- **Velocity out**: CV 0–10 V per step (velocity 0–127 scaled).
  Per-step velocity is generated in both engines and both pitch
  sources, accented by character, scaled by the **Velocity level
  knob** (0–100%) with a **Velocity CV input** (0–10 V adds level
  percentage, clamped). In chord mode all chord channels carry the
  same velocity value. Owner decision.
- **End of pattern out**: trigger pulse when the current pattern
  length (1–4 bars) completes — on the cycle/regeneration boundary
  in Stored mode; at the length boundary in Live mode.
- **Clock out**: pulse on every step at the current division.

Resting steps (density-off or probability-missed): no gate, pitch
holds its last value, velocity outputs 0 V for that step.

## Chord mode

- **Chord mode switch** (panel, default Off). Off: single-note
  arpeggios, mono pitch out. On: each step plays a chord, polyphonic
  pitch out.
- **Chord type selector**: Major, Minor, Diminished, Augmented,
  Major 7, Minor 7, Dominant 7, Suspended 2, Suspended 4. Applies to
  **generated** material only (owner decision): the chord is built
  from the step’s pattern note as root using the selected type,
  independent of scale, then shifted by Transpose and Octave Shift.
- With **input** pitches in chord mode, the chord is the input notes
  themselves, transposed by the pattern step’s movement (the pool
  index walk transposes the whole input chord). The chord type
  selector is ignored for input material.
- Octave Range governs the generated pool in generated mode; in input
  mode with a single root note, chord tones come from the scale pool
  as described under Input material.

## Transpose and octaves

- **Transpose knob**: −24 to +24 semitones snapped, default 0. Spoken
  in semitones (or octaves in Octave unit mode, below).
- **Transpose unit switch**: Semitones / Octaves (3-position family
  with the step buttons below; builder to use a CKSS-style switch for
  two positions plus buttons). In Octaves mode the knob range is
  −2…+2 octaves and display speaks octaves.
- **Transpose Up / Down buttons**: step the transpose by one unit
  (1 semitone or 1 octave per the unit switch). Owner decision.
- **Transpose CV input** with attenuverter: adds whole semitones
  (Quant8 convention), spoken value is knob + CV combined.
- **Octave Range**: 1–4 octaves (selector), knob only, no CV.
- **Octave Shift**: −3…+3 octaves selector/knob with CV input
  (quantised by semitone CV, snapped to whole octaves; spoken
  effective value). Owner decision: both octave controls exist.

## CV inputs summary (owner decisions)

| Input | Behaviour |
|---|---|
| Clock in | Step advance; takes precedence over internal tempo and Gate in |
| Run in | Gate; high = transport running |
| Reset in | Position to step 1 bar 1 at next step |
| Gate in | One step per pulse when no clock patched |
| Pitch in | Polyphonic note set (or single root note) |
| Length CV | Quantised 0–10 V across 1–4 bars |
| Division CV | Quantised 0–10 V across 7 divisions |
| Density CV | 0–10 V adds percentage, clamped 0–100% |
| Probability CV | 0–10 V adds percentage, clamped 0–100% |
| Randomness CV | 0–10 V adds percentage, clamped 0–100% |
| Swing CV | 0–10 V adds swing, clamped 0–75% |
| Transpose CV | Attenuverted, adds whole semitones |
| Octave Shift CV | Adds semitones, snapped to whole octaves |
| Mutation CV | 0–10 V adds percentage, clamped 0–100% |
| Direction CV | Quantised 0–10 V across the 8 shapes |
| Velocity CV | 0–10 V adds level percentage, clamped |
| Tempo CV | 0–10 V adds 0–150 BPM, clamped 30–300 BPM |
| Regenerate trigger | Gate/pulse regenerates stored pattern (Stored engine) |

No CV: Root, Octave Range, Character (owner decisions).

Effective values are spoken while CV is patched (suite rule):
quantities display knob + CV combined where patched.

## Controls summary (panel parameters)

Pitch Source (Auto/Generated/Input), Run switch, Tempo, Division,
Length, Swing, Shape, Character, Density, Probability, Randomness,
Mutation, Pattern Shift, Pattern Shift Bars, Root, Scale, Octave Range, Octave Shift, Transpose,
Transpose unit, Transpose Up, Transpose Down, Chord mode, Chord type,
Gate Length, Tie, Velocity, Lock, Regenerate (button), Reset
(button), Panic (button), Status (tabbable read-only field).

## Status field (owner decision)

Tabbable, read-only, updated by the widget step (Tracker Seq pattern),
speaking position and state, word order per the December 2026
convention (step within bar first, then bar), for example:

`Step 9 Bar 3 Generated 2 bars Up-Down Dubstep`

Contents: Step, Bar, Pitch source (Generated/Input), Length in bars,
Shape, Character. Updated as the pattern plays.

## Presets

Eight factory presets, one per character, each loading that
character’s starting values across division, density, probability,
swing, shape, octave range/shift, velocity level and gate length.
User presets via Rack’s normal preset system. Owner decision.

**Cross-machine presets (owner request 2026-12-12, confirmed):**
Rack presets are JSON files inside the plugin folder and travel
with the `.vcvplugin` unchanged between machines, factory and user
presets alike. Patch JSON embeds the complete module state
(including the stored pattern), and menu export/import JSON backs
up the whole surface. Caveat: MIDI device selections are stored by
device name, so the other machine may need one visit to the MIDI
device menu item if device names or ordering differ; everything
else carries over untouched.

## Persistence

- All state saves in patch JSON (suite rule): mode selectors, engine
  choice, MIDI device/channel selections, generated pattern in Stored
  mode (so a saved patch replays the same pattern), lock state.
- MIDI device stored by name + IDs for cross-machine rebind; absent
  device leaves bindings stored and silent for that input, no crash.
- Context menu scope (owner-approved recommendation 2026-12-12):
  structural, rarely changed, setup-time choices only — pattern
  engine selector (Stored/Live), MIDI device, MIDI channel,
  export/import configuration JSON, and deliberate clear/reset
  actions. Everything touched while playing (Character, Shape,
  Density, Probability, Lock, Regenerate) lives on the panel as
  tabbable controls; genre/character in particular stays on the
  panel for instant, spoken, mid-performance switching.

## RackAccess and panel requirements (non-negotiable)

- Standard Rack widgets/params/ports/menus only. No mouse-only or
  hidden-gesture actions.
- Clear, specific names on every param, port and menu item, including
  dynamic names (status field and any renamed controls use the
  step-within-bar convention).
- Functional groups contiguous in panel layout **and** tab order;
  creation order equals panel order band by band (RackAccess sorts by
  panel position, Rack natively by creation — both must agree).
- VoiceOver values in real-world units (BPM, %, bars, semitones,
  note names); effective values spoken when CV modifies them.
- No focus-stealing: status updates never move focus.
- Panel: standard Rack height; width set at build to fit the control
  bands (expect a wide module, roughly 24–28 HP class). Proposed
  bands, top to bottom: (1) Pitch Source, Run switch, Panic;
  (2) Status field after transport band; (3) Tempo, Division, Length,
  Swing; (4) Shape, Character, Density, Probability, Randomness,
  Mutation, Pattern Shift switch, Pattern Shift Bars; (5) Root, Scale, Octave Range, Octave Shift, Transpose
  cluster (knob, unit, Up/Down); (6) Chord mode, Chord type, Gate
  Length, Tie, Velocity, Lock, Regenerate, Reset buttons/switches;
  jack columns at the panel edges per suite practice. Final layout at
  build, verified by a panel audit and ear test.
- Append-only IDs are n/a for a new module, but enum/param order at
  creation defines tab order — freeze it before first packaging.

## Reliability rules carried over from the suite

- Tempo measurement follows the suite tempo rule (first edge
  time-only, clamp 30–300, 2× interval validity, unpatch clears).
- RNG seeded per module instance, never from globals.
- NaN/Inf guards on all CV-derived values; clamp everything from
  JSON.
- No UI construction from the audio thread; widget-step commits for
  any deferred text/popup work (none planned in v1 beyond the status
  field).
- Extreme division + length combinations must not over-allocate:
  stored pattern storage bounded at 192 steps.

## Open builder details (not owner decisions)

- Exact character default values beyond the table above.
- Gate/velocity behaviour on the exact step a pitch source switches.
- Stored-pattern serialisation format inside patch JSON.
- Whether factory presets live in `presets/` JSON files (expected,
  suite pattern).

## Preset and export note

Export/import of the full module JSON via the context menu is in
v1 (owner decision 2026-12-12, cross-machine presets confirmed), so
a built surface and its presets move between machines with the
plugin folder and one menu action.
