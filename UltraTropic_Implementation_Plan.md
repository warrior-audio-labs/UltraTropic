# Ultra Tropic — Implementation Plan

Build plan for the module specified in `UltraTropic_Design_Spec.md`.
Brand: **Warrior Audio Labs**. Plugin slug: `UltraTropic`.
Build only in phase order; compile after each phase; full sweeps,
packaging, hash-verified install and owner ear testing at the end
(see `UltraTropic_Acceptance_Checklist.md`).

## Frozen foundations (before Phase 1)

- Project folder `Ultra Tropic/` with `src/`, `res/`, `presets/`,
  `plugin.json` (brand Warrior Audio Labs, module name "Ultra Tropic",
  tags Sequencer/Arpeggiator/Utility), Makefile from the suite template.
- **Param enum order frozen at scaffold** in panel-band creation order
  (see spec panel bands). **Input/output enums frozen** in the spec
  CV/output tables order. No later reordering — appends only.
- Copy the Quant8 scale engine (scale tables, degree handling, `.scl`
  parser/compiler) into this project's `src/` as a frozen copy, per
  suite practice for shared engines. Custom Scala: one module-level
  custom slot, degrees stored in patch JSON (cross-machine safe).
  Later Quant8 scale fixes are re-copied per affected package.

## Phase 1 — Transport and clock core

- Module struct, process loop, transport state (run level from panel
  switch OR Run input, hold-position semantics).
- Internal clock 30–300 BPM (default 120), external clock precedence,
  measured-tempo suite rule for display.
- Step scheduler: division steps-per-bar table (4/8/12/16/24/32/48),
  position counters (step in bar, bar in pattern), swing delay of
  alternate steps (ignored on triplets).
- Reset (input + button): position to step 1 bar 1 at next step.
- Panic (button + MIDI CC 123 hook in Phase 3): halt stepping,
  gate/velocity outputs safe-off.

## Phase 2 — Pitch pools

- Generated pool: Root selector (spoken note names), Scale selector
  (27 Quant8 scales + Custom slot), Octave Range 1–4, pool built as
  root + degree offsets across the range (volts = cents/1200).
- Input pool: poly CV channels present (sorted low→high); mono single
  channel treated as root expanded via scale + octave range.
- Pool-change handling: wrap/bounce pattern index into new size.
- Pitch Source Auto/Generated/Input state resolution at step boundaries.

## Phase 3 — MIDI input

- Context-menu device selector + channel selector (Omni default).
- Held-note tracking (note-on/off), velocity ignored for output
  (velocity is generated), CC 123 → Panic.
- Device name/IDs persisted in JSON; absent device = silent input,
  no crash (ConFlyp pattern).

## Phase 4 — Shape walks and Live engine

- Pure walk functions over a pool size: Up, Down, Up-Down, Down-Up,
  Random (per-instance seeded RNG), Side to Side (extremes inward).
  Forward→Up, Backward→Down aliases in Live.
- Live step decision: shape index → pitch, Density bias, Probability
  rest roll, Randomness displacement, character bias.
- Standalone harness for the walk functions (all pool sizes 1–12,
  sequence assertions) before wiring into process().

## Phase 5 — Stored engine

- Pattern storage (max 192 steps): pitch volts, gate, velocity, tie.
- Generation: fill by Density (Euclidean character: even spread),
  pitch indices by shape, velocity by character accents, Randomness
  displacement at generation.
- Playback incl. Forward/Backward order; cycle-boundary renewal by
  Mutation %; Regenerate button + trigger; Lock switch;
  Pattern Shift (switch + bars knob, division-aware bar counting,
  full regen overriding Mutation; Live-mode reseed hook from Phase 4).
- Length changes at bar boundaries; stored pattern serialised in
  patch JSON.

## Phase 6 — Characters and presets

- Character defaults table applied on selection (density, probability,
  swing bias, mutation, gate/velocity tendencies per spec).
- Eight factory preset JSONs (one per character) in `presets/`,
  named by character.

## Phase 7 — Outputs, gate, velocity, chord mode

- Pitch out (mono; polyphonic channel count = chord size in chord
  mode), Gate out with Gate Length and Tie merging, Velocity out
  (generated per step × level knob/CV, 0–10 V), End-of-pattern
  trigger, Clock out at division.
- Chord mode switch + chord type selector (Major, Minor, Diminished,
  Augmented, Major 7, Minor 7, Dominant 7, Suspended 2, Suspended 4):
  generated chords from the step note as root; input chords are the
  held notes transposed by the pattern walk.

## Phase 8 — CV inputs and spoken quantities

- All spec CV inputs with per-input mapping (quantised: Length,
  Division, Octave Shift, Direction; additive %: Density, Probability,
  Randomness, Mutation, Velocity; attenuverted semitones: Transpose;
  additive BPM clamped: Tempo).
- Custom ParamQuantity displays for effective values (knob + CV) in
  real-world units; typed-entry parsing where the display format is
  compound (Transpose, Tempo).
- Transpose cluster: knob −24…+24 st snapped, Octaves/Semitones unit
  switch, Up/Down step buttons.

## Phase 9 — Panel, status field, context menu

- Panel built band by band in creation order = tab order (spec bands),
  standard height, width fitted to labels; SVG labels remapped to the
  final positions; screws.
- Tabbable read-only status field updated in widget step:
  "Step %d Bar %d %s %d bars %s %s" (step within bar first).
- Context menu (scoped per spec): engine Stored/Live submenu, MIDI
  device + channel submenus, Export/Import config JSON (osdialog),
  clear-pattern and reset-defaults actions. Nothing live-critical in
  the menu.

## Phase 10 — Verification, sweeps, packaging

- Compile clean (-Wall -Wextra target), walk harness green.
- Full completion sweeps per workspace AGENTS.md: bug, accessibility
  (tab-order walk, names, status speech), reliability, stability
  (clock/division extremes, pool-size changes, missing MIDI device,
  JSON import clamping), cleanup (behaviour-preserving).
- Panel audit against spec bands before packaging.
- Package `UltraTropic-mac-arm64.vcvplugin` plain-named into
  Desktop test builds, clean-install, installed-vs-dist SHA-256
  verification, update MemoryWrites (project + workspace).
- Owner ear testing per acceptance checklist; fixes in a follow-up
  pass only on owner go-ahead.
