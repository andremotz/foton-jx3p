# ─────────────────────────────────────────────────────────────────────────────
#  fotonJX3P — software programmer (PG-200 replacement) for the Roland JX-3P with the
#  Series Circuits JX-3P MIDI Upgrade Kit. VST3, AU and Standalone.
#
#  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
#  cmake --build build
#  ctest --test-dir build          (unit tests + CoreMIDI loopback)
#
#  JUCE: -DFOTON_JUCE_DIR=<path>; the default is a local JUCE checkout next to this
#  repo (author's setup); otherwise JUCE 9.0.2 is fetched from GitHub.
# ─────────────────────────────────────────────────────────────────────────────
cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS version" FORCE)
# Windows: link the MSVC runtime statically, so the plugin needs no VC++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(FotonJX3P VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Installing after the build is the default on macOS only. On Windows the VST3 folder
# needs administrator rights.
if(APPLE)
    set(FOTON_COPY_DEFAULT ON)
    set(FOTON_FORMATS VST3 AU Standalone)
else()
    set(FOTON_COPY_DEFAULT OFF)
    set(FOTON_FORMATS VST3 Standalone)
endif()
option(FOTON_COPY_PLUGINS "Copy the plugins to the user's plugin folders after the build" ${FOTON_COPY_DEFAULT})

if(MSVC)
    add_compile_options(/utf-8)   # the sources contain UTF-8 string literals
endif()

set(FOTON_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../jd990-editor/host/JUCE" CACHE PATH "JUCE source directory")
if(EXISTS "${FOTON_JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${FOTON_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.2 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Generate the parameter table from spec/params.json (whenever the spec changes)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(PARAM_TABLE ${CMAKE_CURRENT_SOURCE_DIR}/src/generated/ParamTable.h)
add_custom_command(OUTPUT ${PARAM_TABLE}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_params.py
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/spec/params.json ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_params.py
    COMMENT "Parameter table from spec/params.json")
add_custom_target(param_table DEPENDS ${PARAM_TABLE})

# ── Core (no GUI, also used by the tests) ────────────────────────────────────
set(CORE_SOURCES
    src/MidiMapping.cpp src/MidiMapping.h
    src/HardwareLink.cpp src/HardwareLink.h
    src/PresetManager.cpp src/PresetManager.h
    ${PARAM_TABLE})

set(COMMON_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# ── Plugin ───────────────────────────────────────────────────────────────────
juce_add_plugin(FotonJX3P
    COMPANY_NAME "foton"
    PLUGIN_MANUFACTURER_CODE Fotn
    PLUGIN_CODE Jx3P
    FORMATS ${FOTON_FORMATS}
    PRODUCT_NAME "FotonJX3P"
    BUNDLE_ID "de.foton.jx3p"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument External
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    COPY_PLUGIN_AFTER_BUILD ${FOTON_COPY_PLUGINS})

add_dependencies(FotonJX3P param_table)

target_sources(FotonJX3P PRIVATE
    ${CORE_SOURCES}
    src/PluginProcessor.cpp src/PluginProcessor.h
    src/PluginEditor.cpp src/PluginEditor.h
    src/ui/Look.cpp src/ui/Look.h
    src/ui/Controls.cpp src/ui/Controls.h
    src/ui/Panel.cpp src/ui/Panel.h)

target_include_directories(FotonJX3P PRIVATE src)
target_compile_definitions(FotonJX3P PUBLIC ${COMMON_DEFS})
target_link_libraries(FotonJX3P
    PRIVATE juce::juce_audio_utils juce::juce_audio_devices
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ── Tests ────────────────────────────────────────────────────────────────────
enable_testing()
juce_add_console_app(FotonJX3PTests PRODUCT_NAME "FotonJX3PTests")
add_dependencies(FotonJX3PTests param_table)
target_sources(FotonJX3PTests PRIVATE ${CORE_SOURCES} tests/Tests.cpp)
target_include_directories(FotonJX3PTests PRIVATE src)
target_compile_definitions(FotonJX3PTests PRIVATE ${COMMON_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(FotonJX3PTests
    PRIVATE juce::juce_audio_devices juce::juce_audio_basics juce::juce_events juce::juce_core
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
add_test(NAME unit COMMAND FotonJX3PTests)

# ── Visual check: editor rendered offscreen to a PNG ─────────────────────────
add_executable(FotonJX3PSnapshot)
target_sources(FotonJX3PSnapshot PRIVATE tools/snapshot/Snapshot.cpp)
# Uses the already built plugin code (FotonJX3P = SharedCode) with its includes/defines,
# without compiling the JUCE modules a second time.
target_include_directories(FotonJX3PSnapshot PRIVATE src $<TARGET_PROPERTY:FotonJX3P,INCLUDE_DIRECTORIES>)
target_compile_definitions(FotonJX3PSnapshot PRIVATE $<TARGET_PROPERTY:FotonJX3P,COMPILE_DEFINITIONS>)
target_link_libraries(FotonJX3PSnapshot PRIVATE FotonJX3P)
set_target_properties(FotonJX3PSnapshot PROPERTIES EXCLUDE_FROM_ALL TRUE)

# ── End to end: the finished plugin in a mini host (no MIDI port) ────────────
juce_add_console_app(FotonJX3PHostTest PRODUCT_NAME "FotonJX3PHostTest")
target_sources(FotonJX3PHostTest PRIVATE tests/HostTest.cpp)
target_compile_definitions(FotonJX3PHostTest PRIVATE ${COMMON_DEFS}
    JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=$<IF:$<PLATFORM_ID:Darwin>,1,0> JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(FotonJX3PHostTest
    PRIVATE juce::juce_audio_processors juce::juce_audio_devices juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)
set_target_properties(FotonJX3PHostTest PROPERTIES EXCLUDE_FROM_ALL TRUE)
# State/project restore with the plugin code (SharedCode) against virtual ports.
# macOS only: the test needs virtual CoreMIDI ports and the CoreFoundation run loop.
if(APPLE)
    add_executable(FotonJX3PStateTest)
    target_sources(FotonJX3PStateTest PRIVATE tests/StateTest.cpp)
    target_include_directories(FotonJX3PStateTest PRIVATE src $<TARGET_PROPERTY:FotonJX3P,INCLUDE_DIRECTORIES>)
    target_compile_definitions(FotonJX3PStateTest PRIVATE $<TARGET_PROPERTY:FotonJX3P,COMPILE_DEFINITIONS>)
    target_link_libraries(FotonJX3PStateTest PRIVATE FotonJX3P)
    add_test(NAME state COMMAND FotonJX3PStateTest)
endif()

# ctest -R host  (after the build, without a MIDI port)
if(FOTON_COPY_PLUGINS AND APPLE)
    # checks the installed bundles
    add_test(NAME host_vst3 COMMAND FotonJX3PHostTest "$ENV{HOME}/Library/Audio/Plug-Ins/VST3/FotonJX3P.vst3")
    add_test(NAME host_au   COMMAND FotonJX3PHostTest "$ENV{HOME}/Library/Audio/Plug-Ins/Components/FotonJX3P.component")
else()
    # Nothing is installed: load the VST3 straight from the build folder. There is no AU test
    # here, because macOS only instantiates an AU that is installed and registered. Loading
    # by path would silently test whatever copy is installed on the machine.
    add_test(NAME host_vst3 COMMAND FotonJX3PHostTest "$<GENEX_EVAL:$<TARGET_PROPERTY:FotonJX3P_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
endif()
