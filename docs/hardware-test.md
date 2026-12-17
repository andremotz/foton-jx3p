# Hardware checklist for the real JX-3P

Automated tests never touch a real MIDI port. Everything that only the synth itself can answer is checked by hand with this list.

**Status:** the author tested the plugin by hand on a JX-3P with the Series Circuits JX-3P MIDI Upgrade Kit in December 2026 and found no failures. That included the five values the kit's manual leaves open (items 3 to 6). Run the list again after changes to `spec/params.json`, the send engine or the connection handling.

## Preparation

1. Set the protect switch on the JX-3P to **PG-200** (channel 1) and switch the synth off and on.
2. In the plugin select the MIDI output that goes to the JX-3P, channel 1.
3. Listen to the JX-3P through the audio interface. Keep the monitors low: resonance and noise can get loud.

## Checks

| # | What | How | Expected |
|---|---|---|---|
| 1 | Connection | Select the port, then press Manual. | The dot turns green. The synth takes over the sound of the panel. |
| 2 | Notes | Play on the MIDI track, including low and high notes (C2 to C7). | The synth plays every note. Nothing hangs. |
| 3 | DCO-2 Noise (CC 75 = 96) | DCO-2 Waveform to Noise, Source Mix fully right. | Noise. |
| 4 | LFO Fast Random (CC 83 = 96) | LFO Waveform to F.Rnd, VCF LFO Mod up. | A random modulation that is faster than Random. |
| 5 | Fine Tune (CC 12) | Source Mix to the centre, turn DCO-2 Fine Tune. | Beating between the oscillators. |
| 6 | Sustain and Release (CC 28, CC 29) | Turn each knob fully down and fully up. | The envelope changes audibly. |
| 7 | Knob directions | Source Mix at 0, HPF at 0, Cutoff at 10. | Only DCO-1, filter open at the bottom, filter open at the top. |
| 8 | Switch directions | Chorus, VCA Mode, both polarities, all four Freq Mod switches. | The sound matches the position shown on the panel. |
| 9 | Tune | Turn DCO-2 Tune from left to right. | The pitch of DCO-2 moves through its range, centre is unison. |
| 10 | Fast movements | Sweep Cutoff quickly while playing chords. | No hanging notes, no dropped notes, and the final value is correct. If not, increase the CC interval (`HardwareLink::setCcInterval`). |
| 11 | Storing in the synth | Load a preset. On the JX-3P press Write, C, 1. Switch off and on, select C-1. | The same sound. |
| 12 | Velocity mode | Hold "7" while switching on. Play soft and hard notes. | Loudness follows velocity. |
| 13 | Ableton Live | Plugin on a MIDI track, direct port. Play, automate, save the project, load it again. | The synth receives the sound automatically when the project loads. |
| 14 | Bitwig Studio | As 13. Also try host MIDI output with an HW Instrument device. | As 13. |
| 15 | Reconnect | Unplug the MIDI interface and plug it in again. | The dot turns red, then green. The synth receives all values again. |
| 16 | Panic | Hold a note, press Panic. | The note stops. |
| 17 | New instance | Set up a sound on the synth, then add a second plugin instance, or let the DAW rescan plugins. | The sound of the synth does not change. |

## If a value turns out to be wrong

1. Correct it in `spec/params.json`. This file is the only place parameters are defined.
2. Rebuild. The build regenerates `src/generated/ParamTable.h`.
3. Update the independent transcription in `tests/Tests.cpp` and section 5 of [`specification.md`](specification.md).
