# Ultra Tropic

This is Ultratropic, a plug-in for VCV Rack. I looked in VCV rack for an accessible arpeggiator, but a lot of them were not accessible with rack access. I also wanted one that could generate its own patterns, as opposed to just taking input from other sources. So I built Ultratropic. It is feature packed and feature complete. Its main purpose is as an arpeggiator: it has lots of different styles and patterns to choose from. It is completely compatible with rack access and should be also accessible to those blind users using screen readers. It was vibe coded with AI, open code specifically. I am not a software developer and I do not claim to be. If you are a user feel free to go ahead and enjoy the plugin and report any bugs or errors that you find. And if you are a developer and feel that you can make a meaningful improvement to the plugin, then please feel free to submit your contributions for review.

An accessible generative arpeggiator for VCV Rack, built RackAccess-first for
a blind VoiceOver live performer. It can generate its own note patterns from a
root and scale — in characters from psychedelic through dub, dubstep, garage,
and reggae, using Euclidean and Turing generation methods — or arpeggiate
notes supplied by a sequencer, keyboard module, or MIDI controller. Patterns
run over a length of 1 to 4 bars, with a tabbable status field speaking the
playing position at all times.

## Using Ultra Tropic with VoiceOver and RackAccess

**Pitch source** (Auto / Generated / Input) decides where notes come from.
Auto is presence-detected at step boundaries: a Pitch CV cable or held MIDI
notes mean Input behaviour, otherwise Generated (Root + Scale inside the
module). Generated always uses Root + Scale; Input only ever uses supplied
pitches. A single-channel pitch cable acts as one root note, expanded through
the scale and octave range; polyphonic pitch channels and held MIDI notes are
the pool, lowest to highest, re-read every step.

**Pattern engine** (context menu: **Stored** or **Live**, default Stored).
Stored generates a complete pattern, plays it back exactly, then varies it per
cycle by **Mutation** (0% repeats exactly, 100% fully regenerates). Live
decides each step as it plays. **Regenerate pattern** (button and trigger
input) forces a fresh pattern from the next step; **Pattern Lock** holds the
stored pattern untouched; **Pattern Shift** with **Pattern Shift Bars**
(1–64 bars, spoken in bars) fully regenerates every N bars.

**Shape** (8, spoken by name): Up, Down, Up-Down, Down-Up, Random, Forward,
Backward, Side to Side. **Character** (8, spoken by name, no CV): Neutral,
Psychedelic, Dub, Dubstep, Garage, Reggae, Euclidean, Turing — each loads
generation defaults that the knobs and CV then override immediately.

**Generation knobs** (all spoken as effective percent including CV):
**Density** (proportion of steps with notes; fill count in Euclidean),
**Probability** (per-step chance a filled step sounds; failures rest with
pitch holding), **Randomness** (deviation from the shape), **Mutation**,
**Swing** (0–75%), **Velocity level**, plus **Pattern length** (1–4 bars,
spoken as bars), **Step division**, and **Tempo** (30–300 BPM, spoken in BPM;
external clock overrides).

**Melody controls:** **Root** (note names), **Scale** (the 28-scale Quant8
list including Custom Scala, spoken by name), **Octave range** (1–4 octaves),
**Octave shift**, **Transpose** (−24 to +24 with a Semitones/Octaves unit
switch and Transpose up/down buttons, plus a Transpose CV attenuverter knob),
**Gate length** (percent), **Tie legato**, and **Chord mode** with
**Chord type** (Major, Minor, Diminished, Augmented, Major 7, Minor 7,
Dominant 7, Suspended 2, Suspended 4) for polyphonic chord steps from
generated material.

**Transport:** **Run** switch, **Reset pattern** button, and **MIDI Panic**
button. The **Status** field speaks position and state continuously, for
example “Step 9 Bar 3 Generated 2 bars Up-Down Dubstep”.

Eight factory presets (one per character) are included: Neutral, Psychedelic,
Dub, Dubstep, Garage, Reggae, Euclidean, Turing.

## Controls reference

| Control | Range | Default | Spoken value |
|---|---|---|---|
| Pitch source | Auto / Generated / Input | Auto | label |
| Tempo | 30–300 BPM | 120 BPM | BPM, effective with clock/CV |
| Step division | 7 divisions | 16ths (index 3) | label |
| Pattern length | 1–4 bars | 1 bar | bars |
| Swing | 0–75% | 0% | percent, effective with CV |
| Direction shape | 8 shapes | Up | shape name |
| Character | 8 characters | Neutral | character name |
| Density / Probability / Randomness / Mutation | 0–100% | 75 / 100 / 20 / 35% | percent, effective with CV |
| Root | C–B | C | note name |
| Scale | 28 scales | Minor | scale name |
| Octave range | 1–4 octaves | 2 | octaves |
| Transpose | ±24 (unit switchable) | 0 | semitones/octaves |
| Gate length | 1–100% | 50% | percent |
| Velocity level | 0–100% | 80% | percent, effective with CV |

## Ports

| Port | Type | Notes |
|---|---|---|
| Clock / Run / Reset / Gate (step) / Pitch inputs | CV in | transport and pitch material |
| Regenerate Trigger, Tempo CV, Transpose CV, Length CV, Division CV | CV in | performance modulation |
| Density / Probability / Randomness / Swing / Mutation / Direction / Velocity CV | CV in | generation modulation |
| Octave Shift CV | CV in | octave modulation |
| Pitch Output | CV out | mono V/oct, polyphonic in chord mode |
| Gate Output | CV out | mono gate (drives all chord tones together) |
| Velocity Output | CV out | 0–10 V per step |
| End of Pattern Output | CV out | pulse at each pattern-length boundary |
| Clock Output | CV out | pulse every step at the current division |

## Building from source

Requirements: [VCV Rack](https://vcvrack.com/) 2.x and the
[Rack SDK](https://vcvrack.com/downloads/) for your platform, plus GNU Make and a
C++11 compiler. This plugin has no extra dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin.dylib / plugin.dll / plugin.so
make dist       # create dist/UltraTropic-<version>-<os>-<cpu>.vcvplugin
make install    # build and install into your Rack user plugins folder
```

On Windows, build inside MSYS2 (mingw64 shell) with the Windows Rack SDK.
GitHub Actions builds all four packages (macOS x64 and ARM64, Windows x64,
Linux x64) on every push; pushing a tag such as `v2.0.0` publishes them as a
GitHub Release (the tag must match the version in `plugin.json`).

Design notes live in `UltraTropic_Design_Spec.md` with its companion plan and
acceptance checklist.

## Installation

Manual install: unzip the `.vcvplugin` package into Rack’s user plugins folder
(`Documents/Rack2/plugins-mac-arm64/` on macOS ARM64, `plugins-win-x64/` on
Windows, `plugins-lin-x64/` on Linux), then restart Rack. Or use `make install`
when building from source.

## Licence and origins

Ultra Tropic is free software under the **GNU General Public License v3.0 or
later** (see the `LICENSE` file). The scale engine is a frozen copy of the
Quant8 scale engine from the same suite (GPL-3.0-or-later, with its Colundi
Tubbutec data credit in Quant8’s NOTICE); Scala support follows the public
`.scl` format specification.
