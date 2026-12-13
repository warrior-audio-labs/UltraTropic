# Memory Writes - Ultra Tropic

Persistent project memory. Update when decisions are made, builds are
made, or issues are found.

## 2026-12-12 - Design session (owner co-design, questions one at a time)

- New Warrior Audio Labs module: **Ultra Tropic** (slug `UltraTropic`),
  an arpeggiator. Owner name idea, locked by owner. Sits in the Tropic
  family (Tropic Step, Tropic Raine).
- Full spec written to `UltraTropic_Design_Spec.md` in this folder,
  covering all 41 owner decisions from the session. Highlights:
  Pitch Source Auto/Generated/Input (panel, default Auto, presence-
  detected); engines Stored/Live selectable from context menu;
  8 shapes (incl. Down-Up added and Side to Side = extremes working
  inward, owner-approved recommendations); 8 characters (Neutral,
  Psychedelic, Dub, Dubstep, Garage, Reggae, Euclidean, Turing) as
  generation-default bundles with knobs overriding; Quant8 27-scale
  list for generated mode; Length 1-4 bars boundary-applied;
  7 divisions incl. 32nd triplet; Density vs Probability distinction;
  gate length + tie; transpose knob with Octaves/Semitones unit switch
  plus Up/Down buttons; octave range + octave shift pair;
  Run/Reset/Panic (button + CC123); status field speaking
  step-within-bar then bar; 8 factory presets (one per character).
  CV set decided incl. Direction CV, excluding Root/Octave Range/
  Character.
- NOT built yet. No code, no plugin.json, no packaging. Next step:
  owner go-ahead to scaffold and build, then full sweeps, packaging,
  hash-verified install, and owner ear testing per the suite workflow.
- Spec amended 2026-12-12 (owner approved): (1) Pattern Shift transplanted from DSQ/MSQ - panel switch + Pattern Shift Bars knob 1-64 bars default 4, no CV; full regeneration every N bars in Stored mode overriding Mutation at that boundary, algorithmic state reseed in Live mode; bar counting follows the current division (not fixed 16 steps/bar); Lock blocks it. (2) Context menu scoped to structural/setup choices only (engine Stored/Live, MIDI device/channel, export/import JSON, clear/reset actions); Character/genre stays on the panel for instant spoken mid-performance switching - owner accepted the recommendation against menu-based genre selection. (3) Cross-machine presets confirmed: Rack preset JSONs travel with the plugin folder, patch JSON embeds full state incl. stored pattern, menu export/import JSON in v1; only MIDI device name may need one reselection on the other machine. Spec diffs: Stored/Live engine sections, controls summary, panel band 4, persistence menu scope, presets section, closing export note.
- Documentation completed to build standard 2026-12-12 (owner go-ahead on recommendation): added `UltraTropic_Implementation_Plan.md` (Phases 0-10: scaffold/frozen enums, transport, pools, MIDI, walks+Live with standalone harness, Stored, characters/presets, outputs/chord, CV quantities, panel/status/menu, sweeps+packaging) and `UltraTropic_Acceptance_Checklist.md` (by-ear tests: Auto cases incl. mono-root expansion, clock precedence, each shape over a held triad, engines/lock/pattern shift, chord polyphony, transpose cluster, panic/CC123, CV spot checks, cross-machine preset/patch/export round trips, full RackAccess tab walk). Spec firmed: generated Scale reuses the Quant8 scale engine wholesale incl. Custom Scala slot (one module slot, degrees in patch JSON); brand Warrior Audio Labs explicitly tied to plugin.json fields at build. Build-ready; still NOT built - awaiting owner go-ahead to scaffold.
- BUILD COMPLETE 2026-12-12 (owner go-ahead "Begin"): single-file module src/UltraTropic.cpp (~1100 lines) + frozen copies of Quant8 ScaleData.hpp/ScalaParser.hpp (brand Warrior Audio Labs, slug UltraTropic, model "Ultra Tropic"). All spec systems implemented: transport (internal 30-300 BPM + Tempo CV additive, external clock precedence, gate-stepping only when no clock and no internal double-stepping - bug found in sweep and fixed, Run hold-position, Reset pending-to-next-step, Panic button+CC123 latching until Run cycles), Pitch Source Auto/Generated/Input with mono-root scale expansion, Quant8 scales incl. Custom Scala slot (.scl load menu, degrees in patch JSON), 8 shapes (side-to-side extremes-inward, Forward/Backward stored playback order, live aliases), Stored engine (density fills incl. Euclidean spread, mutation renewal, regenerate button+trigger, lock, pattern shift division-aware) and Live engine (Turing register approximation in both engines), 8 characters applying globe defaults on selection (density/probability/swing/mutation/randomness knobs set; patch/preset loads sync lastCharacter so saved values are not overwritten), chord mode (poly pitch out, chord-type generated chords, input chord transposed by pattern offset), transpose cluster (knob, unit switch, Up/Down buttons, attenuverted semitone CV, compound typed entry), octave range+shift, gate length/tie, generated velocity with accents + level knob/CV, EOC + clock outs, 17 CV/trigger inputs with effective-value spoken displays, tabbable status field ("Step %d Bar %d Source Length Shape Character" via locked text field updated in widget step), context menu scoped (engine, MIDI device/channel, .scl load, export/import config JSON with params+data and undo). Panel 420x380, creation order = band order, SVG generated to layout coords. 8 factory presets (presets/UltraTropic/*.vcvpreset, one per character). Verification: compiles clean (no warnings after cleanup of unused tables/duplicate step logic), python replica harness asserts all shape walk sequences for pool sizes 1-6, completion sweep found and fixed the gate+internal double-step bug before final packaging. Packaged plain-named UltraTropic-mac-arm64.vcvplugin to Desktop test builds (Ultra Tropic folder), clean-installed into Rack2 plugins, installed-vs-dist SHA-256 89adb7c2187afd0fddb7698c6e1d5ba30ecf61b50bb61e65945e90f6d9d4ab87 HASH-OK, 8 presets verified installed. RESTART RACK. Owner ear testing pending per UltraTropic_Acceptance_Checklist.md (start with shapes over a held triad, Auto switching, panic, chord polyphony, cross-machine preset round trip).
