# Ultra Tropic — Acceptance Checklist (owner ear tests)

Run after the build is installed and Rack restarted. Tick each item by
ear; report any mismatch with the exact phrase heard and the control
used. Expected speech uses the step-within-bar convention
("Step 9, Bar 3").

## Startup and status

- [ ] Fresh module defaults: Pitch Source Auto, Tempo 120 BPM,
      Division Sixteenth, Length 1 bar, Shape Up, Character Neutral.
- [ ] Status field (tab to it) speaks position then state, e.g.
      "Step 1 Bar 1 Generated 1 bars Up Neutral", and updates as it plays.

## Auto pitch source

- [ ] Nothing patched in, no MIDI notes: Generated notes from Root C
      and the chosen Scale play.
- [ ] Polyphonic pitch cable with a held chord patched in: pattern
      cycles those chord notes instead, position uninterrupted.
- [ ] Releasing all MIDI notes / unpatching pitch: Generated resumes
      from the next step.
- [ ] Mono (single-channel) pitch cable: that note acts as root,
      expanded through the scale across the Octave Range.
- [ ] Pitch Source forced to Generated with input patched: input ignored.
- [ ] Pitch Source forced to Input with nothing present: transport
      runs, gates rest (silence), status source reads Input.

## Clock, division, length, swing

- [ ] Internal clock at 120 BPM with Run on: steady sixteenth steps.
- [ ] External clock patched: takes over; unpatch returns to internal.
- [ ] Gate pulses advance steps only while no clock is patched;
      patching a clock mutes gate stepping.
- [ ] Tempo CV patched: spoken BPM changes with CV and clamps 30–300.
- [ ] Each division (Quarter … 32nd Triplet): steps-per-bar and feel
      match the selector; Division CV steps through divisions.
- [ ] Length 1→4 bars changes apply at a bar boundary, never mid-bar.
- [ ] Swing delays alternate steps; on a triplet division it has no effect.

## Shapes (test over a held three-note chord, Input mode)

- [ ] Up: low, mid, high, repeat. Down: high, mid, low, repeat.
- [ ] Up-Down: low, mid, high, mid, low… Down-Up starts at high.
- [ ] Side to Side: low, high, mid, then repeats from low (extremes inward).
- [ ] Random: no repeating order imposed; Randomness 0 still random
      by shape definition.
- [ ] Forward/Backward in Stored mode play the pattern forwards/reversed;
      in Live mode they alias Up/Down.

## Density, Probability, Randomness

- [ ] Density 0%: generated pattern rests everywhere; 100%: every step filled.
- [ ] Probability rotated below 100%: steps rest at random while the
      pattern position keeps advancing; pitch holds through rests.
- [ ] Randomness 0%: shape followed exactly. 100%: pitches displaced freely.

## Engines, regeneration, pattern shift

- [ ] Stored mode: pattern repeats exactly at Mutation 0%; at 100% a
      fresh pattern each cycle.
- [ ] Regenerate button and trigger input rebuild the pattern immediately.
- [ ] Lock On: regeneration and cycle renewal refuse; pattern identical.
- [ ] Pattern Shift On with Pattern Shift Bars 2: full regeneration
      every 2 bars regardless of Mutation; Lock blocks it.
- [ ] Switching engine Stored↔Live in the context menu takes effect
      without patch damage or silence lockups.

## Characters and presets

- [ ] Each character audibly reshapes generation (density/probability/
      swing feel) and its defaults are spoken on the relevant knobs.
- [ ] Knobs override character defaults immediately after selection.
- [ ] All 8 factory presets load from Rack's preset browser by character name.

## Chord mode

- [ ] Chord mode On + Generated: pitch output goes polyphonic; each
      step sounds the selected chord type built on the pattern note.
- [ ] Chord type selector changes quality (e.g. Major → Minor 7) by ear.
- [ ] Chord mode On + Input chord: held chord sounds as a block,
      transposed by the pattern walk; chord type selector has no effect.
- [ ] Chord mode Off: mono single-note output resumes.

## Transpose and octaves

- [ ] Transpose knob speaks semitones; unit switch to Octaves re-spans
      and re-speaks it; Up/Down buttons step by the selected unit.
- [ ] Transpose CV (attenuverted) shifts by whole semitones; spoken
      value is knob + CV combined.
- [ ] Octave Range widens the generated pool (more notes before wrap);
      Octave Shift moves the whole pattern by octaves, CV included.

## Gate, tie, velocity, outputs

- [ ] Gate Length 100%: gates fill each step; low values: short pulses.
- [ ] Tie On: consecutive notes run under one gate; a rest breaks the tie.
- [ ] Velocity output follows accents; Velocity knob and CV scale it.
- [ ] End-of-pattern trigger pulses once per pattern length.
- [ ] Clock out pulses once per step at the current division.

## Transport safety

- [ ] Run switch and Run input each start/stop; stopping holds position,
      resuming continues mid-pattern.
- [ ] Reset (button and input) returns to Step 1 Bar 1 at the next step
      without changing the stored pattern.
- [ ] Panic button: gate and velocity silence instantly, held MIDI notes
      forgotten, stepping halts until Run again; settings unchanged.
- [ ] MIDI CC 123 from the controller produces the same panic.

## CV spot checks

- [ ] Length, Division, Density, Probability, Randomness, Swing,
      Mutation, Direction, Velocity CVs each audibly move their target
      and speak effective values where patched.
- [ ] Direction CV steps shapes quantised (no in-between values speak).

## Cross-machine

- [ ] Copy the `.vcvplugin` (test-build folder) to the second Mac,
      install, load each factory preset by name.
- [ ] Open a patch saved on Mac 1 on Mac 2: stored pattern, lock state
      and settings intact.
- [ ] MIDI device reselected once in the context menu if the device
      name/order differs; notes then track as expected.
- [ ] Export config JSON on Mac 1, import on Mac 2: surface restored.

## RackAccess walk

- [ ] Tab through the whole panel top to bottom: bands in order
      (source/run/panic, status, tempo/division/length/swing, pattern,
      pitch/transpose/chord, performance, jacks), every stop named
      specifically, status field reachable and current.
