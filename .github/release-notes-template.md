## FotonJX3P __VERSION__

A software PG-200 for the **Roland JX-3P with Series Circuits MIDI Upgrade Kit**.

| Download | System | Formats |
|---|---|---|
| `FotonJX3P-__VERSION__-macOS.zip` | macOS 13+, Apple Silicon and Intel | VST3, AU, Standalone |
| `FotonJX3P-__VERSION__-Windows-x64.zip` | Windows 10/11, 64 bit | VST3, Standalone |
| `FotonJX3P-__VERSION__-Linux-x86_64.tar.gz` | Linux x86_64 | VST3, Standalone |

The plugin is developed and tested on macOS with a real JX-3P. **The Windows and Linux builds are experimental:** they are compiled and tested automatically, but have not been tried with a real synth.

### Install
Every archive contains an `INSTALL.txt`. None of the builds is code-signed.

- **macOS:** copy `FotonJX3P.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `FotonJX3P.component` to `~/Library/Audio/Plug-Ins/Components/`, then remove the quarantine flag and rescan plugins in your DAW:
  ```sh
  xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/FotonJX3P.vst3 ~/Library/Audio/Plug-Ins/Components/FotonJX3P.component
  ```
- **Windows:** copy the folder `FotonJX3P.vst3` to `C:\Program Files\Common Files\VST3\`.
- **Linux:** copy the folder `FotonJX3P.vst3` to `~/.vst3/`.

More in the [README](https://github.com/andremotz/foton-jx3p#readme).

### Changes
__CHANGES__

### Known limitations
Send only (the kit cannot report settings), MIDI channels 1 to 3, no offline bounce. Details are in the README.

Not affiliated with Roland or Series Circuits. Licence: GNU AGPLv3.
