# Build and validation status

Build host: Windows x64, 7 December 2026. This is version 0.1.0, an initial
recompilation of the supplied game, with a replacement SDL2/software engine.

Distribution is now code-only: game assets, the original executable, screenshots,
and previously bundled game packages have been removed. The recovered C program
and platform sources are retained. A legal copy of the game is required.
Results below describe validation before asset removal; running those checks
again requires supplying and converting media from your own installation.

## Artifacts

- Windows 11 x64: built with GCC/MinGW-w64; menu and gameplay captured locally.
  Final optimized build passed all six 340-frame level smoke checks and isolated
  jump/left/right/menu taps, including animation and a 1200×600 letterboxed window.
- Windows 10 x86: built with Visual Studio 2022, Release, static C runtime.
  A 200-frame level 1 run reached original source line 556 and distance -3192
  on this Windows x64 host's x86 compatibility layer. Windows 10 itself has not
  been tested here. Jump/left/right/menu and animation replay checks also passed
  after the pointer-scaling correction.
- Windows 11 ARM64: cross built with LLVM-MinGW 20261202, PE machine ARM64
  (`0xaa64`) verified. No ARM64
  Windows execution environment is available on this host.
- Windows 10 ARM32: cross built with LLVM-MinGW 20261202, PE machine ARMNT
  (`0x1c4`) verified. This is a Win32 ARMNT target. Windows 10 Mobile/UWP packaging and execution are not
  implemented or validated.
- Android ARM64: debug APK built with NDK 26.1.10909125, SDK 35, Gradle 8.11.1,
   Java 17. The former APK contained SDL2, the translated program, and converted media.
  No connected device or emulator image is available for execution tests.
  Both ARM64 native libraries passed checks for 16 KiB ELF load-segment alignment.
- WebAssembly: built with Emscripten 4.0.10. Original menu and racing scene were
  reached in the browser. An IDBFS probe survived a complete page reload and
  was then removed. A full race/progression unlock in the browser was not tested.
- Linux: native SDL2/CMake build recipe provided; no binary built or run here.
- macOS Intel and ARM64: separate/universal build recipes provided; no Apple SDK
  is available here, so no binaries were built or run.
- FreeBSD, OpenBSD, NetBSD: native SDL2 build recipes provided; unbuilt/untested.
- Haiku: native SDL2 build recipe provided; unbuilt/untested.
- iOS ARM64: Xcode bundle integration, asset resources, plist, and button input
  provided; unbuilt/untested. A Mac, iOS SDK, and signing identity are needed.

## Validation evidence

- Recovery decoded 924 instructions from 3,047 program words and 65 strings.
  Branch targets and operand boundaries are checked by the recovery tool.
- All supplied game models and required textures/audio were converted; source
  hashes and conversion details were recorded in `assets/manifest.json` before
  asset removal. Conversion recreates that manifest from a user-supplied copy.
- Final six-level smoke checks passed after the input-scaling correction on the
  optimized x64 binary. They check movement, image data, and independently replayed
  touch actions. Results: `build/tito/validation-final/results.json`.
- A fresh recovery reproduced the generated C, annotated listing, and provenance
  byte for byte. Windows architecture and APK library checks are recorded in
  `build/tito/artifact-checks.json`.
- The original progress-writing subroutine saved level 4 as a null-terminated
  string; the original startup routine read that value back successfully.
- Text traces and results are retained under `build/tito/validation*/`.
  Browser and rendered game screenshots have been removed with the assets.

## Fidelity and coverage limits

Complete races, all obstacle interactions, exact collision behavior, sound
comparison, and pixel equivalence have not been established against the original
engine. All six unattended smoke races encounter falling; those tests demonstrate
execution and rendering, not that the tracks are fully playable. The original
executable was inspected but was not launched for side-by-side comparison.

The translated level-completion code checks level 5 twice and has no corresponding
level 6 finish threshold. This original behavior is preserved. Graphics use
approximate lighting, fog, material handling, and interpolated model transforms.

The browser SDL audio backend emits a deprecated ScriptProcessorNode warning.
Progress writes are queued to avoid overlapping filesystem sync callbacks;
the final storage probe passed after reload without that warning. No Android or ARM device
performance measurements are available. See README.md for build instructions
and the ARM32/UWP distinction.
