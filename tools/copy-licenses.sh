#!/usr/bin/env bash
# Copies the licence texts of the third-party code inside the plugin binaries
# from a JUCE checkout into a release package.
#   tools/copy-licenses.sh <JUCE folder> <package folder>
set -euo pipefail
J="$1"; P="$2"
mkdir -p "$P/licenses"
cp LICENSE THIRD-PARTY-NOTICES.md "$P/"
cp "$J/LICENSE.md"                                                               "$P/licenses/JUCE-LICENSE.md"
cp "$J/modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt" "$P/licenses/VST3_SDK-LICENSE.txt"
cp "$J/modules/juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt"             "$P/licenses/AudioUnitSDK-LICENSE.txt"
cp "$J/modules/juce_graphics/fonts/harfbuzz/COPYING"                             "$P/licenses/HarfBuzz-COPYING.txt"
cp "$J/modules/juce_graphics/unicode/sheenbidi/LICENSE"                          "$P/licenses/SheenBidi-LICENSE.txt"
cp "$J/modules/juce_graphics/drawables/lunasvg/LICENSE"                          "$P/licenses/lunasvg-LICENSE.txt"
cp "$J/modules/juce_graphics/drawables/lunasvg/plutovg/LICENSE"                  "$P/licenses/plutovg-LICENSE.txt"
cp "$J/modules/juce_graphics/image_formats/pnglib/LICENSE"                       "$P/licenses/libpng-LICENSE.txt"
cp "$J/modules/juce_core/zip/zlib/LICENSE"                                       "$P/licenses/zlib-LICENSE.txt"
