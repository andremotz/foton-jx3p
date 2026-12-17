# CLAUDE.md

The project language is **English**: documentation, comments, user interface and commit messages.

## What this is

A VST3/AU/Standalone plugin (JUCE 9) that remote-controls a real **Roland JX-3P fitted with the Series Circuits JX-3P MIDI Upgrade Kit** over MIDI and replaces the PG-200 programmer. The author uses it in Bitwig Studio and Ableton Live.

Requirements in short:
- send only
- save presets
- pass notes through

Specification: `docs/specification.md`. Checklist for the hardware: `docs/hardware-test.md`. The look was designed in an internal, unpublished UI specification that the author approved.

## Rules that are not obvious

- **`spec/params.json` is the single source of the parameters.** `src/generated/ParamTable.h` is generated, never edit it by hand. The source for every change is the kit's manual (V5.02, chapter 6).
- **The position on the panel is not the CC value.** On is the upper position on the panel, but the kit uses Off = 0. The same goes for polarity (Normal = 64) and VCA Mode (ENV = 64). Every position carries its CC value explicitly, and `tests/Tests.cpp` checks that against an independent transcription of the manual.
- **Never change the order or the IDs of the 32 host parameters.** Stored automation in projects would break.
- **`verified`** is `true` for all 32 parameters since the manual test on the device (December 2026), including Noise 96, Fast Random 96 and CC 12/28/29. A new value that the manual does not settle gets `false`. The hint line then shows a warning.
- **No MIDI from the audio thread.** `processBlock` writes lock-free into the FIFO of `HardwareLink`, and a separate thread sends. Notes have priority. CCs are coalesced (last value wins) and sent 2 ms apart, because MIDI DIN carries about 3 bytes per ms.
- **Do not pass program change or the parameter CCs from the DAW through.** The synth and the plugin would drift apart.
- **Tests never use real ports.** `FotonJX3PTests` and `FotonJX3PStateTest` use virtual CoreMIDI ports. `FotonJX3PHostTest` works without any port. The state test briefly writes `~/Library/Application Support/FotonJX3P/settings.xml` and restores the file afterwards.
- **A new instance opens no port.** The last used port is only suggested. Otherwise every load of the plugin, including pluginval and auval, would overwrite the edit buffer of the real JX-3P. Only two things open a port: the user's selection, and `setStateInformation` of a saved project.
- **Strings with non-ASCII characters** go through `ui::T ("…")` (UTF-8). `juce::String (const char*)` expects ASCII and asserts in debug builds otherwise.

## Commands

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build   # installs VST3+AU
cmake --build build --target FotonJX3PHostTest FotonJX3PStateTest && ctest --test-dir build --output-on-failure
cmake --build build --target FotonJX3PSnapshot && build/FotonJX3PSnapshot /tmp/p.png 1.5
/Applications/pluginval.app/Contents/MacOS/pluginval --strictness-level 10 "$HOME/Library/Audio/Plug-Ins/VST3/FotonJX3P.vst3"
auval -v aumu Jx3P Fotn
```

## Publishing

- Public repo: `github.com/andremotz/foton-jx3p`, licence **AGPLv3**, because JUCE is licensed under AGPLv3 or commercially. Third-party licences are listed in `THIRD-PARTY-NOTICES.md`. The release zip ships the full texts in `licenses/`.
- **Never change the plugin's identity:** `PLUGIN_MANUFACTURER_CODE Fotn`, `PLUGIN_CODE Jx3P`, `BUNDLE_ID de.foton.jx3p`. Saved DAW projects would no longer find the plugin. The display name `FotonJX3P` may change.
- CI (`.github/workflows/ci.yml`): pushes build on the author's self-hosted runner `mac-studio` (fast, never installs the plugin, no AU test). Pull requests and `main` also get the full run on a GitHub-hosted runner. The release build runs on `mac-studio`.
- **The self-hosted runner must only run code the author pushed.** Keep pull requests on GitHub-hosted runners, and keep the repository setting "Require approval for all external contributors". Never approve a pull request run that changes `runs-on`.
- **Windows and Linux builds are experimental** (VST3 + Standalone, GitHub-hosted runners). They are compiled and tested in CI, never with a real synth. Say so wherever they are offered. `StateTest` and the loopback test are macOS only.
- Release: raise `project(VERSION)` in `CMakeLists.txt` and push the tag `vX.Y.Z`. `release.yml` builds one archive per platform and creates only a **draft**. Publishing is done by hand.
- Builds are neither signed nor notarized (no Apple Developer account). README and `INSTALL.txt` explain `xattr -dr com.apple.quarantine`.
- Mention Roland, JX-3P and PG-200 only descriptively, no Roland logo. The "not affiliated" notice is in the README.
- The reference photos of the hardware are internal and must never be committed.
