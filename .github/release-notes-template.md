## FotonJX3P __VERSION__

A software PG-200 for the **Roland JX-3P with Series Circuits MIDI Upgrade Kit**. The plugin comes as VST3, AU and Standalone for macOS 13+ and runs natively on Apple Silicon and Intel (Universal binary).

### Install
1. Unzip `FotonJX3P-__VERSION__-macOS.zip`.
2. Copy `FotonJX3P.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `FotonJX3P.component` to `~/Library/Audio/Plug-Ins/Components/`.
3. **These builds are not signed or notarized.** Remove the quarantine flag, then rescan plugins in your DAW:
   ```sh
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/FotonJX3P.vst3 ~/Library/Audio/Plug-Ins/Components/FotonJX3P.component
   ```

See `INSTALL.txt` in the zip and the [README](https://github.com/andremotz/foton-jx3p#readme) for details.

### Changes
__CHANGES__

### Known limitations
Send only (the kit cannot report settings), MIDI channels 1 to 3, no offline bounce, macOS only. Details are in the README.

Not affiliated with Roland or Series Circuits. Licence: GNU AGPLv3.
