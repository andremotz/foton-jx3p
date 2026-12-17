# FotonJX3P

A software programmer for the **Roland JX-3P** fitted with the **Series Circuits JX-3P MIDI Upgrade Kit**: a VST3 / AU / Standalone plugin that replaces the PG-200 inside your DAW. It is made on and for macOS; Windows and Linux builds are available as experimental.

- Controls all 32 sound parameters of the JX-3P via MIDI CC. Every knob and switch can be automated in the DAW.
- Saves and loads presets in the plugin and with the DAW project. When a project is loaded, the plugin sends the sound to the synth.
- Passes notes, pitch bend and sustain from the DAW track through to the JX-3P.
- Sends only. The JX-3P cannot report its settings back over MIDI.
- Opens the MIDI port directly, so it also works in Ableton Live, which limits MIDI output from plugins. There is also an optional "host MIDI out" mode.

![Panel](docs/panel.png)

> **Not affiliated with Roland or Series Circuits.** Roland, JX-3P and PG-200 are trademarks of Roland Corporation; the names are only used to describe compatibility. The panel graphics are drawn from scratch.

## Requirements

- A Roland JX-3P with the **Series Circuits JX-3P MIDI Upgrade Kit**. This is the kit installed in the author's JX-3P, and the one the plugin is built and tested for. A stock JX-3P only understands notes over MIDI, and other retrofits (Kiwi-3P, Organix, …) use different control maps.
- macOS 13 or newer (Apple Silicon or Intel). Experimental: Windows 10/11 (64 bit) and Linux (x86_64), VST3 and Standalone only. These builds are compiled and tested automatically, but have not been tried with a real JX-3P.
- A DAW that hosts VST3 or AU instruments. The plugin is made for Bitwig Studio and Ableton Live.

## Installation

Download the archive for your system from [Releases](../../releases). Each one contains an `INSTALL.txt`.

### macOS

1. Unzip `FotonJX3P-<version>-macOS.zip`.
2. Copy the plugins:
   - `FotonJX3P.vst3` → `~/Library/Audio/Plug-Ins/VST3/`
   - `FotonJX3P.component` → `~/Library/Audio/Plug-Ins/Components/`
   - `FotonJX3P.app` (standalone, optional) → `/Applications/`
3. **The builds are not signed with a Developer ID or notarized**, so macOS blocks them at first. In Terminal, remove the quarantine flag:
   ```sh
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/FotonJX3P.vst3 \
                                  ~/Library/Audio/Plug-Ins/Components/FotonJX3P.component
   ```
4. Rescan plugins in your DAW. If the AU does not show up, log out and back in, or run `killall -9 AudioComponentRegistrar`.

### Windows (experimental)

1. Unzip `FotonJX3P-<version>-Windows-x64.zip`.
2. Copy the folder `FotonJX3P.vst3` to `C:\Program Files\Common Files\VST3\`. `FotonJX3P.exe` is the standalone version.
3. The files are not code-signed. If SmartScreen warns, choose "More info", then "Run anyway".
4. On Windows a MIDI output can usually be opened by only one program at a time. If the plugin cannot open the port, switch that output off in the DAW's MIDI settings, or use the plugin's "Host MIDI out" mode.

### Linux (experimental)

1. Unpack `FotonJX3P-<version>-Linux-x86_64.tar.gz`.
2. Copy the folder `FotonJX3P.vst3` to `~/.vst3/`. `FotonJX3P` is the standalone version.

## Usage

1. Select the MIDI channel on the JX-3P at power-up with the protect switch: PG-200 = 1, PG-200 Protect = 2, MIDI = 3.
2. Put **FotonJX3P** on an instrument/MIDI track.
3. Top right: choose the MIDI output that goes to the JX-3P, and the channel. When the dot turns green, all 32 values are sent.
4. Monitor or record the JX-3P through your audio interface. The plugin itself outputs silence.

- **Manual** resends all values.
- **Write** stores the current sound as a plugin preset (on macOS in `~/Library/Application Support/FotonJX3P/Presets/`). Presets can be exported as a `.mid` file containing the CCs.
- **Panic** (bottom right) releases hanging notes.
- The JX-3P memory banks C/D can only be written with the synth's own Write button.

## Known limitations

- **One direction only.** The kit cannot report the synth's settings, so the plugin cannot read a sound from the JX-3P. After touching the synth's own controls, press **Manual** to bring it back to the panel.
- **MIDI channels 1 to 3 only.** The channel is set on the synth at power-up.
- **Velocity** only works in the kit's velocity mode (hold "7" while switching on).
- **No offline bounce.** During offline rendering the plugin sends no notes. Record the JX-3P in real time.
- **Note timing.** In direct port mode notes can be late by up to one audio block. Use a small audio buffer, or the host MIDI out mode if your DAW can route it.
- **Parameter speed.** At most one parameter change every 2 ms reaches the synth, because a MIDI cable is slow. Fast sweeps are thinned out and always end on the correct value.
- **Windows and Linux are experimental**, and none of the builds is code-signed or notarized.

## Building from source

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build                 # builds and installs VST3 + AU into ~/Library/Audio/Plug-Ins
cmake --build build --target FotonJX3PHostTest
ctest --test-dir build --output-on-failure
```

- JUCE 9.0.2 is taken from `-DFOTON_JUCE_DIR=…`. If that folder does not exist, the build fetches JUCE from GitHub.
- Universal binary on macOS: `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`.
- Windows needs Visual Studio 2022, Linux the usual JUCE packages (see `.github/workflows/ci.yml`). On these systems the build does not install the plugin.
- `-DFOTON_COPY_PLUGINS=OFF` builds without installing.
- Tests never touch real MIDI ports. They use virtual CoreMIDI ports or no port at all.

## Documentation

- [`docs/specification.md`](docs/specification.md): what the plugin does and how it is built, including the full MIDI map
- [`docs/hardware-test.md`](docs/hardware-test.md): checklist for tests on the real synth

## License

[GNU AGPLv3](LICENSE). Third-party components: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
