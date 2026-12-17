# FotonJX3P specification

Version 0.1.0 · 2026-12-17

FotonJX3P is a software programmer for the Roland JX-3P. It replaces the PG-200 hardware programmer with a plugin that runs inside a DAW. This document describes what the plugin does, how it is built and why the main decisions were taken.

Contents:

1. [Purpose and scope](#1-purpose-and-scope)
2. [Target hardware](#2-target-hardware)
3. [Sources](#3-sources)
4. [Requirements](#4-requirements)
5. [MIDI implementation](#5-midi-implementation)
6. [Parameters](#6-parameters)
7. [Architecture](#7-architecture)
8. [Send engine](#8-send-engine)
9. [Connection handling](#9-connection-handling)
10. [State, settings and presets](#10-state-settings-and-presets)
11. [User interface](#11-user-interface)
12. [Host integration](#12-host-integration)
13. [Tests](#13-tests)
14. [Build and release](#14-build-and-release)
15. [Known limitations](#15-known-limitations)
16. [Design decisions](#16-design-decisions)
17. [Possible future work](#17-possible-future-work)

---

## 1. Purpose and scope

The JX-3P has no knobs for its sound parameters. Roland sold the PG-200 programmer for that, a separate box with one control per parameter. FotonJX3P gives a JX-3P owner the same panel as a plugin, with three things the PG-200 cannot do:

- **Automation.** Every control is a host parameter, so the DAW can record and play back movements.
- **Total recall.** The DAW project stores the sound. Loading the project sends the sound to the synth.
- **Presets.** Sounds are saved as files on the computer and can be exchanged.

The plugin controls a real instrument. It is not an emulation and produces no sound of its own.

**In scope**

- All 32 sound parameters of the JX-3P, sent as MIDI control changes.
- Passing notes, pitch bend and the hold pedal from the DAW track to the synth.
- Presets as files, and the full sound in the DAW project.
- VST3, AU and a standalone app on macOS. This is the platform the plugin is developed and tested on.
- VST3 and a standalone app on Windows and Linux, as experimental builds (see 12.1).

**Out of scope**

- Reading settings back from the synth. The MIDI kit offers no way to do that (see 5.5).
- Writing into the synth's memory banks C and D. That only works with the Write button on the synth.
- Sound emulation.

## 2. Target hardware

The plugin needs a Roland JX-3P fitted with the **Series Circuits JX-3P MIDI Upgrade Kit**. This is the kit installed in the author's JX-3P, and the plugin was developed and tested against it.

A stock JX-3P understands only notes over MIDI. The kit replaces the firmware and adds, among other things:

- control of all PG-200 parameters by MIDI control change
- MIDI channels 1 to 3
- pitch bend, hold pedal and program change
- an optional velocity mode

Other MIDI retrofits for the JX-3P (for example Kiwi-3P or Organix) use different control maps and are not supported.

## 3. Sources

| What | Source |
|---|---|
| CC numbers and values, channels, note range | Series Circuits JX-3P MIDI Upgrade Kit, *User Manual V5.02* (2023-06-15), chapters 3 to 6 |
| Panel layout and control behaviour | Roland PG-200 (original layout), and an internal UI specification with an HTML prototype that the author approved. That material is not published. |
| Values the manual leaves open | Manual tests on the author's JX-3P, December 2026 (see 5.3) |

**`spec/params.json` is the single source for all parameters.** `tools/gen_params.py` generates `src/generated/ParamTable.h` from it. The build runs the generator whenever the spec changes. The generator refuses to produce a table unless:

- there are exactly 32 parameters
- no ID and no CC number appears twice
- every CC lies in the kit's ranges (12 to 29 and 72 to 85)
- every switch position has its own CC value
- bipolar knobs default to the centre value 64

## 4. Requirements

### 4.1 Functional

| ID | Requirement |
|---|---|
| F1 | The plugin controls all 32 PG-200 parameters of the JX-3P over MIDI. |
| F2 | The plugin only sends. It never expects an answer from the synth. |
| F3 | Notes, pitch bend and hold from the DAW track reach the synth on the selected channel. |
| F4 | Program changes and parameter CCs coming from the DAW are not passed on, so the panel and the synth cannot drift apart. |
| F5 | All parameters are automatable host parameters with fixed IDs and a fixed order. |
| F6 | The DAW project stores the sound, the preset name, the MIDI port, the channel and the output mode. |
| F7 | Loading a project or a preset sends all 32 values to the synth. |
| F8 | Presets are saved as files, can be browsed, overwritten and deleted. |
| F9 | Presets can be exported to and imported from a standard MIDI file holding the 32 CCs. |
| F10 | The plugin can open the MIDI port itself, independent of the DAW's MIDI routing. |
| F11 | Alternatively the plugin sends the same messages through its own MIDI output for the DAW to route. |
| F12 | A missing MIDI port is reconnected automatically when it appears, followed by a full send. |
| F13 | A panic function ends hanging notes. |
| F14 | The plugin runs as VST3 and AU in Bitwig Studio and Ableton Live, and as a standalone app. |

### 4.2 Safety

| ID | Requirement |
|---|---|
| S1 | A newly created plugin instance never opens a MIDI port and never sends anything by itself. Loading the plugin, including scans by a DAW, pluginval or auval, must not overwrite the sound currently in the synth. |
| S2 | Only two actions open a port: the user selects one, or a saved project is restored. |
| S3 | Closing the port, changing the channel and unloading the plugin leave no hanging notes. |
| S4 | Automated tests never use real MIDI ports. |

### 4.3 Quality

| ID | Requirement |
|---|---|
| Q1 | The audio thread never blocks on MIDI output, allocates or takes a lock. |
| Q2 | Notes are never delayed by parameter data. |
| Q3 | Parameter data never exceeds what a MIDI DIN cable can carry (about 3 bytes per millisecond). |
| Q4 | The panel looks like the original PG-200 and scales from 60 % to 200 %. |
| Q5 | The plugin passes pluginval at strictness 10 and Apple's auval. |

## 5. MIDI implementation

### 5.1 Knobs (value 0 to 127)

| CC | Parameter | | CC | Parameter |
|---|---|---|---|---|
| 12 | DCO-2 Fine Tune | | 21 | VCF LFO Mod |
| 13 | DCO-2 Tune | | 22 | VCF Pitch Follow |
| 14 | DCO ENV depth | | 23 | VCA Level |
| 15 | DCO LFO depth | | 24 | LFO Rate |
| 16 | VCF Source Mix | | 25 | LFO Delay Time |
| 17 | VCF HPF | | 26 | Attack |
| 18 | VCF Resonance | | 27 | Decay |
| 19 | VCF Cutoff Freq | | 28 | Sustain |
| 20 | VCF ENV Mod | | 29 | Release |

The plugin sends the 7-bit value unchanged.

### 5.2 Switches and selectors

**The order of the positions on the panel is not the order of the CC values.** On the PG-200, "On" is the upper position, but the kit uses Off = 0. For that reason every position carries its CC value explicitly in `spec/params.json`, and a unit test compares the table with an independent transcription of the manual.

| CC | Parameter | Panel position → CC value |
|---|---|---|
| 72 / 74 | DCO-1 / DCO-2 Range | 16' → 0 · 8' → 32 · 4' → 64 |
| 73 | DCO-1 Waveform | Saw → 0 · Pulse → 32 · Square → 64 |
| 75 | DCO-2 Waveform | Saw → 0 · Pulse → 32 · Square → 64 · Noise → 96 |
| 76 | DCO-2 Cross Mod | Off → 0 · Sync → 32 · Metal → 64 |
| 77 | VCF ENV Polarity | Normal → 64 · Inverted → 0 |
| 78 | VCA Mode | ENV → 64 · Gate → 0 |
| 79 / 80 | DCO-2 Freq Mod ENV / LFO | On → 64 · Off → 0 |
| 81 / 82 | DCO-1 Freq Mod ENV / LFO | On → 64 · Off → 0 |
| 83 | LFO Waveform | Sine → 0 · Square → 32 · Random → 64 · Fast Random → 96 |
| 84 | DCO ENV Polarity | Normal → 64 · Inverted → 0 |
| 85 | Chorus | On → 64 · Off → 0 |

The manual calls the first LFO waveform "Triangle". The panel shows the PG-200's sine symbol.

### 5.3 Values confirmed on the device

The manual is not clear about five items. They were derived, then confirmed in manual tests on the author's JX-3P in December 2026:

| Item | Why it was unclear |
|---|---|
| DCO-2 Waveform Noise = 96 | The manual lists only Saw, Pulse and Square for CC 75. The value 96 follows the grid of CC 83. |
| LFO Waveform Fast Random = 96 | The PG-200 has only three positions. The kit adds a fourth. |
| CC 12 (Fine Tune), CC 28 (Sustain), CC 29 (Release) | They appear in the parameter table but not in the MIDI implementation chart, which lists 13 to 27. |

Each parameter has a `verified` flag in `spec/params.json`. All 32 are `true`. If a parameter is ever added with `verified: false`, the hint line in the plugin shows a warning for it.

### 5.4 Channel, notes and other messages

- **Channel 1 to 3.** The synth's channel is set at power-up with the protect switch: PG-200 = 1, PG-200 Protect = 2, MIDI = 3. The plugin offers only these three.
- **Notes 36 to 96** (C2 to C7). The synth transposes notes outside this range by itself.
- **Velocity** only has an effect in the kit's velocity mode (hold "7" while switching on). In that mode the synth's own keyboard and sequencer are off.
- **Pitch bend, hold (CC 64) and All Notes Off** are received by the synth.
- **Program change** is received by the synth, but the plugin does not pass it on.
- A known bug of the original firmware remains: LFO delay acts on MIDI notes only in velocity mode.

### 5.5 What the kit does not offer

The kit has no SysEx and no dump request. Nothing can be read from the synth. This is why the plugin only sends (F2) and why it sends all 32 values whenever its own state might differ from the synth's.

### 5.6 What the plugin passes on from the DAW

| Incoming from the DAW track | Action |
|---|---|
| Note On, Note Off | forwarded, moved to the device channel |
| Pitch bend | forwarded, moved to the device channel |
| CC 64 (hold) | forwarded, moved to the device channel |
| All Notes Off, All Sound Off | forwarded as All Notes Off |
| Program change | dropped |
| CC 12 to 29 and 72 to 85 | dropped. Use the plugin's parameters instead. |
| All other CCs, aftertouch, SysEx, clock | dropped |

The incoming channel does not matter. Every forwarded message is rewritten to the device channel.

### 5.7 What the plugin sends by itself

| Message | When |
|---|---|
| CC for one parameter | the parameter changed (panel, automation, preset) |
| All 32 CCs ("full send") | see 8.4 |
| Note Off for each sounding note, then CC 64 = 0, then All Notes Off | panic, channel change (on the old channel), closing the port, unloading the plugin |

## 6. Parameters

The table lists the 32 host parameters in their fixed order. The ID is what the DAW stores for automation, and what preset files use.

| # | ID | Name in the host | Kind | CC | Range or positions | Default |
|---|---|---|---|---|---|---|
| 1 | `dco1_range` | DCO-1 Range | selector | 72 | 16' = 0 · 8' = 32 · 4' = 64 | 8' |
| 2 | `dco1_waveform` | DCO-1 Waveform | selector | 73 | Saw = 0 · Pulse = 32 · Square = 64 | Saw |
| 3 | `dco1_fmod_lfo` | DCO-1 Freq Mod LFO | switch | 82 | On = 64 · Off = 0 | Off |
| 4 | `dco1_fmod_env` | DCO-1 Freq Mod ENV | switch | 81 | On = 64 · Off = 0 | Off |
| 5 | `dco2_range` | DCO-2 Range | selector | 74 | 16' = 0 · 8' = 32 · 4' = 64 | 8' |
| 6 | `dco2_waveform` | DCO-2 Waveform | selector | 75 | Saw = 0 · Pulse = 32 · Square = 64 · Noise = 96 | Saw |
| 7 | `dco2_crossmod` | DCO-2 Cross Mod | selector | 76 | Off = 0 · Sync = 32 · Metal = 64 | Off |
| 8 | `dco2_tune` | DCO-2 Tune | knob | 13 | 0–127, bipolar, centre 64 | 64 |
| 9 | `dco2_fine` | DCO-2 Fine Tune | knob | 12 | 0–127, bipolar, centre 64 | 64 |
| 10 | `dco2_fmod_lfo` | DCO-2 Freq Mod LFO | switch | 80 | On = 64 · Off = 0 | Off |
| 11 | `dco2_fmod_env` | DCO-2 Freq Mod ENV | switch | 79 | On = 64 · Off = 0 | Off |
| 12 | `dco_lfo_depth` | DCO Mod LFO | knob | 15 | 0–127 | 0 |
| 13 | `dco_env_depth` | DCO Mod ENV | knob | 14 | 0–127 | 0 |
| 14 | `dco_env_polarity` | DCO Mod ENV Polarity | switch | 84 | Normal = 64 · Inverted = 0 | Normal |
| 15 | `vcf_source_mix` | VCF Source Mix | knob | 16 | 0–127 (0 = DCO-1, 127 = DCO-2) | 64 |
| 16 | `vcf_hpf` | VCF HPF | knob | 17 | 0–127 | 0 |
| 17 | `vcf_cutoff` | VCF Cutoff Freq | knob | 19 | 0–127 | 89 |
| 18 | `vcf_resonance` | VCF Resonance | knob | 18 | 0–127 | 19 |
| 19 | `vcf_lfo_mod` | VCF LFO Mod | knob | 21 | 0–127 | 0 |
| 20 | `vcf_env_mod` | VCF ENV Mod | knob | 20 | 0–127 | 38 |
| 21 | `vcf_pitch_follow` | VCF Pitch Follow | knob | 22 | 0–127 (panel mark "100%" at 80 % of the travel) | 102 |
| 22 | `vcf_env_polarity` | VCF ENV Polarity | switch | 77 | Normal = 64 · Inverted = 0 | Normal |
| 23 | `vca_mode` | VCA Mode | switch | 78 | ENV = 64 · Gate = 0 | ENV |
| 24 | `vca_level` | VCA Level | knob | 23 | 0–127 | 89 |
| 25 | `chorus` | Chorus | switch | 85 | On = 64 · Off = 0 | Off |
| 26 | `lfo_waveform` | LFO Waveform | selector | 83 | Sine = 0 · Square = 32 · Random = 64 · Fast Random = 96 | Sine |
| 27 | `lfo_delay` | LFO Delay Time | knob | 25 | 0–127 | 0 |
| 28 | `lfo_rate` | LFO Rate | knob | 24 | 0–127 | 64 |
| 29 | `env_attack` | Envelope Attack | knob | 26 | 0–127 | 6 |
| 30 | `env_decay` | Envelope Decay | knob | 27 | 0–127 | 51 |
| 31 | `env_sustain` | Envelope Sustain | knob | 28 | 0–127 | 76 |
| 32 | `env_release` | Envelope Release | knob | 29 | 0–127 | 38 |

The defaults form the **Init** sound.

**Rules**

- **IDs and order never change.** Otherwise automation stored in existing projects breaks.
- **Knobs** are integer host parameters from 0 to 127.
- **Switches and selectors** are choice parameters. The host shows the position names and steps through them.
- **Value display.** Knobs show the PG-200 scale of 0.0 to 10.0 (`value × 10 / 127`). Bipolar knobs show −5.0 to +5.0 with 0.0 at the centre value 64.
- **Natural value.** Inside the plugin a parameter value is either the 7-bit knob value or the index of the switch position. `ccValueFor` converts it to the CC value at the moment of sending.
- **Reverse mapping.** When CC values are read from a MIDI file, a switch takes the position with the largest CC value that is not above the received value. Values below the lowest defined value select the lowest position.

## 7. Architecture

### 7.1 Modules

```
spec/params.json          single source of the 32 parameters
tools/gen_params.py       validates the spec, writes src/generated/ParamTable.h
src/MidiMapping.*         parameter <-> CC mapping, pass-through filter, CcDiffer (no I/O)
src/HardwareLink.*        MIDI port, sender thread, FIFO, coalescing, pacing, panic
src/PresetManager.*       .jx3p read/write, .mid import/export
src/PluginProcessor.*     host parameters, state, output modes, reconnect
src/PluginEditor.*        top bar, footer, menus, dialogs, scaling
src/ui/Look.*             colours, grain, symbols, shadows, flat look for bars
src/ui/Controls.*         knob/selector, slide switch, cap button
src/ui/Panel.*            PG-200 layout, cached static background
tests/                    unit tests, state test, host test (see 13)
tools/snapshot/           renders the editor to a PNG without a DAW
```

`MidiMapping` and `PresetManager` have no dependency on the plugin or the user interface. `HardwareLink` talks to a `MidiSink` interface, so tests can replace the real port with a recorder.

### 7.2 Threads

| Thread | What it does | What it must not do |
|---|---|---|
| Audio thread (`processBlock`) | filters incoming MIDI, pushes notes into the FIFO, or writes to the host MIDI output | block, allocate, lock, send MIDI |
| Sender thread (`"fotonJX3P MIDI"`, high priority) | owns all output to the port: drains the FIFO, sends panic sequences and paced CCs | — |
| Message thread | user interface, opening and closing ports, reconnect timer, preset files | — |
| Any thread | sets a wanted parameter value (atomic), requests a full send or a panic (atomic flags) | — |

### 7.3 Data flow

```
 DAW track ──notes──▶ processBlock ──filter──▶ lock-free FIFO ─┐
                                                               ├─▶ sender thread ──▶ MIDI port ──▶ JX-3P
 panel / automation / preset ──▶ wanted[32] (atomics) ─────────┘
                                                               
 host MIDI output mode:  processBlock writes notes and paced CCs into the plugin's MIDI output instead
```

The 32 wanted values are the only description of the sound the synth should have. The user interface, automation and preset loading all write to host parameters. A parameter listener copies each change into `wanted`. The sender compares `wanted` with what it last sent.

## 8. Send engine

### 8.1 FIFO for notes

- A lock-free single-producer FIFO with 2048 entries of up to 3 bytes each.
- The audio thread is the only writer. If the FIFO is full, the message is dropped and counted. The audio thread never waits.
- The sender thread drains the whole FIFO at the start of every pass, before anything else.

### 8.2 Coalescing parameter changes

`CcDiffer` remembers the last CC value sent for each parameter and compares it with the wanted value.

- Only changed values are sent.
- If a value changes several times between two passes, only the latest one is sent ("last value wins"). A fast sweep over all 128 values becomes a handful of CCs.
- A round-robin cursor makes sure that one busy parameter cannot starve the others.
- `invalidate()` marks all 32 as unsent. This is how a full send works.

### 8.3 Pacing

- The sender sends **one CC per interval**. The interval is 2 ms by default (`HardwareLink::setCcInterval`).
- Reason: MIDI DIN carries 31250 bit/s, about 3 bytes per millisecond. One CC is 3 bytes. A 2 ms gap uses at most half the cable and leaves room for notes.
- Notes are sent immediately and are not paced.
- The sender wakes every 1 ms while parameter data is pending, otherwise every 2 ms.

### 8.4 Full send

All 32 values are sent:

- when a port is opened or reconnected
- when the channel changes
- when a project is restored
- when a preset or Init is loaded
- when the user presses Manual

A full send takes about 64 ms at the default interval.

### 8.5 Order within one sender pass

1. Drain the FIFO (notes, pitch bend, hold).
2. If the channel changed: panic sequence on the old channel.
3. If a panic was requested: panic sequence on the current channel.
4. If a full send was requested: mark all values as unsent.
5. If the interval has elapsed and a value differs: send one CC.

Draining comes first on purpose. If the panic ran first, a note still waiting in the FIFO would be sent after it and hang.

### 8.6 Panic and hanging notes

The sender tracks which notes it has sent and not yet ended, per channel. The panic sequence is:

1. Note Off for every tracked note
2. CC 64 = 0 (hold off)
3. All Notes Off

It runs on the Panic button, on the old channel after a channel change, when the port is closed and when the plugin is unloaded.

### 8.7 Host MIDI output mode

In this mode nothing goes through `HardwareLink`. `processBlock` writes into the plugin's MIDI output:

- Notes keep their sample position.
- Parameter CCs use the same coalescing. A budget limits them to one CC per 2 ms of audio, independent of the block size: each block adds `samples / (sample rate × 0.002)` to the budget, capped at 8. The allowed CCs are spread evenly over the block.

### 8.8 Offline rendering

When the host renders offline, the plugin forwards no notes and writes no CCs to the host output. A hardware synth cannot be rendered faster than real time. Parameter changes still reach the directly opened port through the sender thread.

## 9. Connection handling

### 9.1 Output modes

| Mode | Use | Behaviour |
|---|---|---|
| **Direct port** (default) | Ableton Live, Bitwig, any DAW | The plugin opens the MIDI output to the synth itself. It does not depend on the DAW's MIDI routing. Ableton Live restricts MIDI output from plugins, so this is the mode that works there. |
| **Host MIDI output** | DAWs that route plugin MIDI to hardware, for example Bitwig's HW Instrument | The same messages appear at the plugin's MIDI output. The DAW routes them. |
| **No output** | | Nothing is sent. |

### 9.2 New instances

A new instance:

- takes over the last used **channel**
- marks the last used **port** in the list as "last used", but does not open it
- sends nothing

This satisfies S1. The last used port and channel are kept in a global settings file (see 10.2).

### 9.3 Opening, closing and reconnecting

- Selecting a port opens it and triggers a full send.
- Restoring a project opens the stored port on the message thread and triggers a full send.
- If the stored port does not exist (interface switched off), the plugin remembers it. A timer checks every 1.5 s, also while the editor is closed. When the port appears, the plugin opens it and does a full send.
- If an open port disappears, the plugin closes it and waits for it in the same way.
- Closing a port runs the panic sequence first.

### 9.4 Status indicator

| Dot | Meaning |
|---|---|
| green | direct port open |
| red | the selected port is missing |
| blue | host MIDI output mode |
| grey | no output |

## 10. State, settings and presets

### 10.1 Plugin state in the DAW project

The state is XML, written with JUCE's `copyXmlToBinary`. The root is the parameter tree `JX3P` with the 32 parameter values. A child `Settings` holds:

| Property | Content |
|---|---|
| `presetName` | name shown in the top bar |
| `presetFile` | path of the preset file, if the sound came from one |
| `modified` | whether the sound was changed since loading or saving |
| `portId`, `portName` | the MIDI output |
| `channel` | 1 to 3 |
| `output` | output mode |

Restoring a state sets the parameters, then requests a full send and opens the port (F7, S2).

### 10.2 Global settings

`~/Library/Application Support/FotonJX3P/settings.xml` keeps the last used port (`portId`, `portName`) and `channel`. It is written when the user selects a port or a channel. It only feeds the suggestions for new instances.

### 10.3 Preset files (`.jx3p`)

Presets live in `~/Library/Application Support/FotonJX3P/Presets/`. One file is one sound:

```xml
<JX3PPreset version="1" name="Fat Fifth">
  <param id="dco1_range" value="1"/>
  <param id="dco1_waveform" value="0"/>
  …
  <param id="env_release" value="38"/>
</JX3PPreset>
```

- `value` is the natural value: 0 to 127 for knobs, the position index for switches.
- Parameters are identified by ID, not by position in the file.
- A missing or unknown parameter keeps its Init value. Values are clamped to the valid range. A file therefore stays loadable if parameters are ever added.
- The file name is the preset name made safe for the file system. The `name` attribute keeps the original name.
- The preset list is sorted by name in natural order.

### 10.4 MIDI file export and import

- **Export** writes a standard MIDI file (format 0, 96 ticks per quarter note) with the 32 CCs on the current channel, 4 ticks apart. Played back by any sequencer, it sets the synth to the sound. This is the same kind of data the kit's manual describes for storing sounds in a sequencer.
- **Import** reads `.mid` and `.jx3p`. From a MIDI file, every CC that belongs to a parameter is used, on any channel and track. The last value per parameter wins. Parameters that do not occur keep their current value. Switches use the reverse mapping from section 6.

### 10.5 Preset operations

| Operation | Behaviour |
|---|---|
| Load | sets all parameters as one undoable gesture per parameter, clears the modified flag, full send |
| Save (Write) | asks for a name. Overwriting a different existing preset needs confirmation. |
| Previous / next | steps through the sorted list |
| Init | loads the defaults from the spec |
| Delete | moves the file of the current preset to the Trash after confirmation |
| Show folder | opens the preset folder in Finder |

A changed sound is marked with an asterisk after the preset name until it is saved or another preset is loaded.

### 10.6 Storing a sound in the synth

The plugin cannot write to the synth's memory. To keep a sound in bank C or D:

1. Load the preset in the plugin. It is now in the synth's edit buffer.
2. On the JX-3P press Write, then the bank (C or D), then the number.

### 10.7 Factory sounds

The plugin ships only the Init sound. The parameter values of the 32 Roland factory sounds are not available from a reliable source, and invented values are not shipped under the factory names.

## 11. User interface

### 11.1 Layout

The window has three parts: a flat top bar (48 pt), the panel (660 pt) and a flat footer (32 pt). The design size is 1200 × 740 pt.

```
┌──────────────────────────────────────────────────────────────────────────┐
│ ☰  FotonJX3P    ◀ preset name ▶                ● MIDI output   channel   │
├─ DCO-1 ─┬───── DCO-2 ─────┬────── VCF ──────┬─ VCA ──┬───────────────────┤
│ Range   │ Range    Tune   │ Source   HPF    │ Mode   │  ▰▰▰▰▰▰▰▰▰        │
│ Wave    │ Wave     Fine   │ Cutoff   Res    │ Level  │  foton            │
│ FreqMod │ CrossMod FreqMod│ LFO Mod  ENV Mod│        │  JX3P             │
│ LFO     │ ENV   ←  Pol    │ Pitch F. Pol    │ Chorus │                   │
├────── LFO ───────┬────────── Envelope ───────────────┴───────────────────┤
│ Wave  Delay  Rate │ Attack  Decay  Sustain  Release       Manual   Write  │
├──────────────────────────────────────────────────────────────────────────┤
│ hint line                              last CC · sent count      Panic   │
└──────────────────────────────────────────────────────────────────────────┘
```

The panel follows the original PG-200: the same sections, the same positions of the controls within each section, the same legends.

**Differences from the PG-200**

- The top right shows "foton JX3P" and "MIDI PROGRAMMER FOR JX-3P" where the original carries the manufacturer's logo. The panel contains no Roland branding.
- LFO Waveform has a fourth detent "F.Rnd" (Fast Random), because the kit offers it.
- Manual and Write act on the plugin (see 11.4).

### 11.2 Scaling

The window can be resized from 60 % to 200 % with a fixed aspect ratio. The content is laid out once in design coordinates and scaled with a transform, so every proportion stays exact.

### 11.3 Controls

| Control | Appearance | Operation |
|---|---|---|
| **Knob** | aluminium cap, pointer, 300° travel, printed scale 0 to 10 | drag vertically: 200 px for the full range, with Shift 900 px (fine). Mouse wheel. Double-click, or Cmd/Alt-click: default value. |
| **Selector** | knob with detents at ±45° (3 positions) or −60°/−20°/+20°/+60° (4 positions), symbols printed around it | drag: 18 px per step. Mouse wheel. Double-click: default. |
| **Slide switch** | two-position switch with printed legends or symbols | click toggles. Mouse wheel selects the position. |
| **Cap button** | silver cap with an LED window | click |

Every change made on the panel is reported to the host as a complete gesture (begin, change, end), so automation recording and undo work in the DAW.

### 11.4 Manual and Write

- **Manual** sends all 32 values again. Its LED flashes. Use it after switching the synth on or after touching controls on another programmer.
- **Write** opens the save dialog for a plugin preset. Its LED blinks while the dialog is open.

### 11.5 Top bar

- **Menu (☰) and preset name.** Both open the preset menu: the preset list, save, Init, import, export as MIDI file, delete, show folder, send all values, and the plugin version.
- **◀ ▶** load the previous and next preset.
- **Status dot** (see 9.4).
- **MIDI output.** Lists the available MIDI outputs, with the last used one marked, plus the entries for host MIDI output and no output.
- **Channel.** 1, 2 or 3.

### 11.6 Footer

- **Hint line.** Shows section, name and value of the control under the mouse or last moved, together with the message that is sent, for example `CC 19 = 80`. A parameter with `verified: false` would add a warning.
- **Status.** The last CC sent and the number of messages sent.
- **Panic.** Ends all notes (see 8.6).

The editor refreshes 20 times per second and repaints only the footer and the status dot.

### 11.7 Look

- Black panel with fine grain, red bars, off-white print.
- Light comes from the top left and never moves. Shadows fall to the bottom right.
- When a knob turns, the pointer and the knurled rim turn. The highlight on the aluminium cap stays where it is, as it would under a fixed lamp.
- Buttons are silver.
- Everything static (grain, print, scales, shadows) is painted once into a cached background image. The controls paint only their moving parts.
- All graphics are drawn in code. The plugin contains no photos and no bitmaps of the original device.
- Typeface: Helvetica Neue.

## 12. Host integration

| Property | Value |
|---|---|
| Formats | VST3, AU (`aumu`), Standalone |
| Type | instrument, MIDI input and MIDI output |
| Audio | one stereo output (mono accepted), always silent |
| Name | FotonJX3P |
| Manufacturer code / plugin code | `Fotn` / `Jx3P` |
| Bundle ID | `de.foton.jx3p` |
| Minimum system | macOS 13 |
| Architectures | arm64 and x86_64 (universal) in releases |

- **The codes and the bundle ID are the plugin's identity and never change.** DAW projects find the plugin by them.
- The host's program name is the current preset name.
### 12.1 Platforms

| | macOS | Windows | Linux |
|---|---|---|---|
| Formats | VST3, AU, Standalone | VST3, Standalone | VST3, Standalone |
| Architecture | arm64 and x86_64 | x64 | x86_64 |
| Status | developed and tested with a real JX-3P | experimental | experimental |
| Automated tests | unit, state, host (VST3 and AU), pluginval, auval | unit, host (VST3) | unit, host (VST3) |
| Settings and presets | `~/Library/Application Support/FotonJX3P/` | `%APPDATA%\FotonJX3P\` | `~/.config/FotonJX3P/` |
| Typeface | Helvetica Neue | Arial | the system's default sans-serif |

"Experimental" means: the build compiles, the unit tests and the VST3 host test pass, and CI renders a picture of the editor. Nobody has tried it with a real synth.

Platform differences in the code:

- **Windows timer.** The sender thread raises the system timer resolution to 1 ms while it runs. With the default of 15.6 ms a full send would take half a second.
- **Windows MIDI ports.** A MIDI output can usually be opened by only one program at a time. If the DAW holds the port, direct port mode fails, and host MIDI output mode is the way out.
- **Windows runtime.** The MSVC runtime is linked statically, so no redistributable is needed.
- **State test and loopback test** need virtual MIDI ports and run on macOS only.

- The audio the user hears comes from the synth through the audio interface. In the DAW this needs a separate audio track or an external-instrument device that listens to the interface input.

## 13. Tests

No automated test uses a real MIDI port (S4). They use a recording sink, virtual CoreMIDI ports created by the test itself, or no port.

### 13.1 Unit tests (`FotonJX3PTests`)

| Group | Checks |
|---|---|
| Mapping | 32 parameters. CC numbers and values equal an independent transcription of the manual. Reverse mapping. Bipolar defaults. Thresholds for switches on import. |
| Filter | Notes are moved to the device channel. Pitch bend, hold and All Notes Off pass. Program change, parameter CCs, other CCs, SysEx and aftertouch are dropped. |
| Differ | First pass sends all 32. Afterwards only changes, and only the latest value. `invalidate()` and the count limit. |
| Link | On connect: all 32 values on the device channel, with a gap between CCs. A fast sweep is coalesced. Notes from the audio thread arrive and are tracked. Panic ends hanging notes only. A channel change clears the old channel and fills the new one. A full FIFO drops instead of blocking. |
| Presets | `.jx3p` round trip including awkward names. MIDI file export and import. Invalid files. |
| Loopback | The core sends through a real CoreMIDI port that the test creates itself, and the test receives the data again. |

### 13.2 State test (`FotonJX3PStateTest`)

Runs the plugin's processor in-process against a virtual port:

- a new instance opens no port and sends nothing
- the last used port is suggested
- restoring a project opens the port and sends 32 CCs with the restored values on the restored channel
- notes and hold pass through
- loading a preset sends all values and clears the modified flag. Moving a control sets it.
- host MIDI output: all 32 CCs appear at the plugin's output at no more than one per 2 ms, and notes appear on the right channel
- a port that appears later is connected automatically, followed by a full send

The test temporarily writes the global settings file and restores it afterwards.

### 13.3 Host test (`FotonJX3PHostTest`)

Loads the built VST3 and AU in a minimal host, without any port:

- the MIDI output stays empty and the audio is silent
- 32 named parameters exist
- Cutoff fully open displays "10.0"
- the state survives a save and restore through the plugin format

### 13.4 External validators

- `pluginval --strictness-level 10` for VST3 and AU
- `auval -v aumu Jx3P Fotn`

### 13.5 Visual check

`FotonJX3PSnapshot` renders the editor to a PNG without a DAW. `docs/panel.png` is made this way.

### 13.6 Hardware

Tests on the real synth are manual. The checklist is [`hardware-test.md`](hardware-test.md).

## 14. Build and release

- **Toolchain:** CMake 3.22 or newer, a C++20 compiler, Python 3 (for the generator), JUCE 9.0.2.
- **JUCE** is taken from `FOTON_JUCE_DIR` if that folder exists. Otherwise CMake fetches JUCE 9.0.2 from GitHub.
- **`FOTON_COPY_PLUGINS`** (default on) installs VST3 and AU into `~/Library/Audio/Plug-Ins` after the build.
- **CI** (`.github/workflows/ci.yml`) builds and tests every push on the author's self-hosted macOS runner. That job never installs the plugin and has no AU test. Pull requests and `main` get the full run, including the AU, on a GitHub-hosted macOS runner.
- **Runner security:** the self-hosted runner only runs code the author pushed. Pull requests stay on GitHub-hosted runners, and the repository requires approval before workflows from outside contributors run.
- **Windows and Linux** are built and tested on GitHub-hosted runners for every push and pull request.
- **Release** (`.github/workflows/release.yml`) runs for a tag `vX.Y.Z`, the macOS part on the self-hosted runner:
  1. checks that the tag matches `project(VERSION)` in `CMakeLists.txt`
  2. builds VST3, AU and Standalone as universal binaries
  3. runs the unit tests
  4. on macOS signs the bundles ad hoc; packs one archive per platform with the plugins, `INSTALL.txt`, the licence and all third-party licence texts, plus a SHA-256 checksum
  5. creates a **draft** release. Publishing is a manual step.
- **Signing:** the builds are ad-hoc signed only, not signed with a Developer ID and not notarized. Users remove the quarantine flag as described in the README.
- **Licence:** GNU AGPLv3, because JUCE is available under AGPLv3 or a commercial licence. Third-party components are listed in `THIRD-PARTY-NOTICES.md`.

## 15. Known limitations

- **One direction.** The plugin cannot know what the synth is set to. After touching the synth's own controls or a hardware PG-200, press Manual to bring the synth back to the panel.
- **Channels 1 to 3 only**, set on the synth at power-up.
- **Velocity** needs the kit's velocity mode.
- **No offline bounce.** Record the synth in real time.
- **Note timing in direct port mode.** Notes leave through the sender thread, not sample-accurately. They can be late by up to one audio block plus about 2 ms. Use a small audio buffer, or host MIDI output mode if the DAW can route it.
- **Parameter resolution** is 7 bit, as the kit defines it.
- **Parameter speed.** At most one parameter change every 2 ms reaches the synth. Automation of many parameters at once is thinned out, always ending on the correct final values.
- **Two instances on the same port and channel** both send their sound. The last full send wins.
- **Windows and Linux builds are experimental**, and no build is code-signed or notarized.

## 16. Design decisions

| Decision | Reason |
|---|---|
| The plugin opens the MIDI port itself | Ableton Live does not route MIDI from a plugin to a hardware port in a usable way. A direct port works the same in every DAW. |
| Host MIDI output as a second mode | Some DAWs route plugin MIDI well and then give sample-accurate timing. |
| A new instance does not open a port | Otherwise every plugin scan would overwrite the sound in the synth. |
| Program change is not passed on | A program change would switch the synth to a stored sound while the panel still shows the old one. |
| Parameter CCs from the DAW are not passed on | The same reason. Automation belongs on the plugin's parameters. |
| One table generated from `spec/params.json` | CC numbers, values and defaults exist in exactly one place, and the generator checks them. |
| CC values stored per position | Panel order and CC order differ for several switches. An explicit value per position rules out inversion mistakes. |
| Sender thread with FIFO | MIDI output can block. The audio thread must not. |
| Coalescing and 2 ms pacing | A MIDI cable is slow. Sending every intermediate value would delay notes and the final value. |
| Full send on every doubtful occasion | The synth cannot be asked, so the plugin makes sure. |
| Fourth LFO position on the panel | The kit provides Fast Random. Hiding it would withhold a feature of the synth. |
| No factory sounds | Their values are not reliably documented. |
| Graphics drawn in code | Sharp at every scale, and no third-party images in the repository. |
| AGPLv3 | Required by JUCE's open-source licence. |

## 17. Possible future work

- An automated test against the real synth: send MIDI, record the synth's output and measure the effect of each parameter.
- A patch randomiser and patch comparison.
- A measured recommendation for the CC interval.
- Developer ID signing and notarization.
- Support for other MIDI retrofits through additional parameter tables.
