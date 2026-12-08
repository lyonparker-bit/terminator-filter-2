# Terminator Filter

Stereo resonant filter (LP / BP / HP) with a Phaser <> Flanger morph knob.

## How the filter and the FX interact (this is what makes it wide)
- One LFO sweeps the **filter cutoff** itself; left and right use LFOs offset by the **Width** knob (up to half a cycle), so the sweep moves around the stereo field.
- The **phaser** notches follow the filtered cutoff.
- The **flanger** delay time moves opposite to the cutoff, and its feedback is taken from the filtered signal, so resonance and comb filtering stack.
- **Phaser <> Flanger** crossfades between the two, **FX Mix** blends against the clean filter.

## Build (Windows / macOS / Linux)
Requirements: CMake 3.22+, a C++17 compiler (Visual Studio 2022, Xcode, or gcc/clang), git.

```
cmake -B build
cmake --build build --config Release
```

The first configure downloads JUCE. The VST3 is copied to your system VST3 folder after the build
(also found under `build/TerminatorFilter_artefacts/Release/VST3`). A Standalone app is built too, handy for testing.

Change `COMPANY_NAME` and the four-character codes in `CMakeLists.txt` to your own.

## Presets
Defined at the top of `Source/PluginProcessor.cpp`. Add or edit rows in the `presets[]` table.
