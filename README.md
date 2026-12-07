# Tito Mine Cart Racing — portable C recompilation

A legal copy of the game is required.

This is a code-only distribution. Original and converted game assets are not
included. Obtain the game separately and convert assets from your own installation
before building or playing.

This project recovers the embedded program from the supplied Tito executable and
compiles its 924 instructions into C11. The runtime loads the original six tracks,
cart, animation, HUD, menu, textures, and sound after format conversion. It uses
SDL2 for windows, events, audio, and presenting an 800×600 software framebuffer.
The original Windows engine and DirectX DLLs are not required at runtime.

This is an initial port. The renderer, material effects, and triangle/box collision
implementation are replacements for DarkBASIC's engine. Pixel accuracy and full
race completion have not been established against the original executable.
The supplied game has not been launched during recovery.

## Play

Prepare your own assets and build using the instructions below, then run
`tito.exe` (or `tito` on Unix) beside the converted `assets/` directory.
Press Space or Return to leave the publisher logo; choose a level with 1–6.
Use Left/Right arrows or A/D to change tracks, Space to jump, and Escape for
the selection menu. Escape on the selection menu exits. F11 toggles fullscreen.
F2 toggles clickable buttons. `--buttons` enables them at startup.

Android and iOS show START, level buttons, LEFT, RIGHT, JUMP, and MENU.
Touch supports multiple fingers and scales with the viewport. Keyboard and mouse
remain available. Brief presses are latched for one frame, including on Web.
On the Web, click the canvas to focus it and enable audio.

The supplied `Data.txt` already unlocks all six levels; this initial state is
preserved. Later progress goes to SDL's per-user preference directory, Android's
private files directory, or Web IndexedDB, rather than modifying the asset files.
`--save DIR` overrides this location; the directory must already exist.

## Current platform coverage

See `BUILD_STATUS.md` for the actual artifacts and test results. CMake has native
build paths for Windows, Linux, macOS, BSD, and Haiku, and separate Android,
iOS, and Emscripten paths. A platform with a build recipe is not necessarily a
tested port. Apple, BSD, Haiku, and Linux builds require their own SDK/host.

Windows ARM32 output is a Win32 ARMNT executable for systems exposing that ABI.
It is not an AppX/UWP package for Windows 10 Mobile or an ARM32 Store sandbox.
Those systems need an additional UWP adaptation and packaging step.

## Prepare from the original installation

From the source root, with Python 3.9+, supply your legal installation under
`game/` or substitute its path in these commands. No original executable or
media is distributed with this project:

```sh
python -m pip install -r tools/tito/requirements.txt
python tools/tito/recover.py "game/Tito Mine Cart Racing.EXE" --output build/tito/generated
python tools/tito/convert_assets.py --game game --output build/tito/assets
```

`program.txt` is an annotated instruction listing. `program.json` includes the
source executable hash. `assets/manifest.json` records original media hashes,
mesh frame counts, and conversion provenance. Models use a little-endian mesh
format; textures are BMP, and audio is 48 kHz stereo 16-bit PCM WAV.

Assimp and the Python media libraries are build tools only. Cross builds can
reuse media prepared on another host.

## Build from the prepared source archive

The source archive includes the recovered C program in `generated/`, the C
runtime, conversion tools, and platform build files. Assets are supplied by you.
First convert media from your legal installation (the recovered C need not be
regenerated), then build. Replace `/path/to/tito` with the extracted source root
and `/path/to/legal/game` with your game installation:

```sh
python -m pip install -r tools/tito/requirements.txt
python tools/tito/convert_assets.py --game /path/to/legal/game --output assets
cmake -S runtime/tito -B out -DCMAKE_BUILD_TYPE=Release -DTITO_REGENERATE_PROGRAM=OFF -DTITO_PREPARE_ASSETS=OFF -DTITO_GENERATED_DIR=/path/to/tito/generated -DTITO_ASSETS_DIR=/path/to/tito/assets
cmake --build out --config Release --parallel
```

For this workspace, use absolute `build/tito/generated` and `build/tito/assets`
paths instead. Without the two OFF options, CMake performs recovery and
conversion automatically from `game/`.

CMake 3.22+, a C11 compiler, and SDL2 2.0.18+ development files are required.
SDL2 2.32.10 is fetched if no development package is found. Use
`-DTITO_FETCH_SDL=OFF` to require an installed SDL2, or
`-DTITO_SDL_SOURCE_DIR=/path/to/SDL2` to use an existing source tree.
For offline builds, obtain SDL2 source separately and set `TITO_SDL_SOURCE_DIR`.

To create a code-only source ZIP after recovery, run
`python tools/tito/package.py --generated /path/to/tito/generated --output dist`.
The packager excludes assets, screenshots, binaries, and build caches.

## Windows 10 x86 and Windows 11 x64

Use Visual Studio 2022 with the Windows SDK and C++ build tools (the game itself
is C). Add `-G "Visual Studio 17 2022" -A Win32` for x86 or `-A x64` for x64 to
the prepared-source configuration command. Build Release. The executable and
assets are in `out/Release/`. Visual Studio builds use its C runtime; install
the matching Visual C++ Redistributable if that runtime is not already present,
or configure `-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded` for a static runtime
(used by the supplied x86 Release binary).
MinGW-w64 also works with Ninja.

## Windows ARM64 and ARM32

An LLVM-MinGW distribution provides cross compilers and Windows libraries for
both ARM variants. Add the following to the prepared-source CMake command, using
Ninja, a separate output directory for each architecture, and absolute paths:

```sh
-G Ninja -DCMAKE_TOOLCHAIN_FILE=/path/to/tito/runtime/tito/platform/windows/llvm-mingw.cmake -DLLVM_MINGW_ROOT=/path/to/llvm-mingw -DTITO_WINDOWS_ARCH=aarch64
```

Use `armv7` instead of `aarch64` for ARM32. The same toolchain accepts `i686`
and `x86_64`. This produces ordinary Win32 executables, with the ARM32 limitation
described above. Matching hardware is required for runtime verification.

## Linux, BSD, and Haiku

Install the platform compiler, CMake, and SDL2 development package, then use the
prepared-source build command. Typical dependency commands are:

```sh
# Debian/Ubuntu
sudo apt install build-essential cmake pkg-config libsdl2-dev
# FreeBSD
sudo pkg install cmake pkgconf sdl2
# OpenBSD
doas pkg_add cmake sdl2
# NetBSD (pkgin)
sudo pkgin install cmake pkgconf SDL2
# Haiku, x86_64 or gcc2 hybrid's secondary modern compiler toolchain
pkgman install cmake libsdl2_devel
```

Use the modern GCC/Clang toolchain on Haiku; its legacy GCC2 compiler cannot
compile C11. BSD here means recipes for FreeBSD/OpenBSD/NetBSD with SDL2, not
a claim of certification on every BSD release. Build with the target system's
native SDL2 so its video and audio backend dependencies resolve correctly.
`cmake --install out --prefix /your/package` installs the executable and assets.

## macOS Intel and Apple Silicon

On a Mac with Xcode Command Line Tools, install CMake and SDL2 development
files, or let CMake fetch SDL2. Add `-DCMAKE_OSX_ARCHITECTURES=x86_64` for Intel,
`-DCMAKE_OSX_ARCHITECTURES=arm64` for Apple Silicon, or
`'-DCMAKE_OSX_ARCHITECTURES=x86_64;arm64'` for a universal build. The SDL2
dependency must contain the same architectures; use the SDL2 source build for
a universal executable. The desktop result is an executable with adjacent
assets. App signing, notarization, and a desktop app bundle are not included.

## iOS ARM64

Prepare media before configuring on a Mac with Xcode and the iOS SDK. Use the
prepared-source options above with:

```sh
cmake -S runtime/tito -B out/ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 -DTITO_REGENERATE_PROGRAM=OFF -DTITO_PREPARE_ASSETS=OFF -DTITO_GENERATED_DIR=/path/to/tito/generated -DTITO_ASSETS_DIR=/path/to/tito/assets
cmake --build out/ios --config Release
```

The bundle includes the converted assets, landscape orientation, and button
controls. Configure a signing team in Xcode to install it on a device. No iOS
binary or IPA is produced on the current Windows host, and this recipe remains
unverified. Simulator testing needs its own SDK and output directory.

## Android ARM64

Requires Java 17, Gradle 8.11.1, Android SDK 35, NDK 26.1.10909125, CMake 3.22.1,
and SDL2 source (including its Java activity code). The Gradle project is
`runtime/tito/platform/android`. Configure `ANDROID_HOME` or `local.properties`.
From the source root:

```sh
gradle -p runtime/tito/platform/android assembleDebug -Psdl2Dir=/path/to/SDL2 -PtitoAssets=/path/to/tito/assets -PtitoGenerated=/path/to/tito/generated
```

The workspace can omit `titoGenerated` to recover C from `game/` automatically.
The APK appears in `app/build/outputs/apk/debug/app-debug.apk`. It uses application
ID `org.titorecomp.racing`, minSdk 23, arm64-v8a, and a debug signing certificate.
Native ELF segments are linked for 16 KiB page alignment. The debug APK can be
installed locally; a release signing key and release packaging are separate.

If Android Studio's CMake integration is unavailable, build native libraries
with regular CMake and the NDK's `build/cmake/android.toolchain.cmake`,
`-DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-23`, and the same prepared-source
options. Put `libmain.so` and `libSDL2.so` under `jni/arm64-v8a/`, then pass
`-PtitoNative=/absolute/path/to/jni` to Gradle. This bypasses externalNativeBuild.

## WebAssembly

Activate Emscripten (tested with 4.0.10), then use:

```sh
emcmake cmake -S runtime/tito -B out/web -DCMAKE_BUILD_TYPE=Release -DTITO_REGENERATE_PROGRAM=OFF -DTITO_PREPARE_ASSETS=OFF -DTITO_GENERATED_DIR=/path/to/tito/generated -DTITO_ASSETS_DIR=/path/to/tito/assets
cmake --build out/web --parallel
python -m http.server 8000 --directory out/web
```

Open `http://localhost:8000/tito.html`. Serve `tito.html`, `tito.js`, `tito.wasm`,
and `tito.data` together over HTTP(S). Opening a file URL will not work. The
initial media download is about 61 MiB before HTTP compression. No cross-origin
isolation headers or threads are needed. Browser audio starts after interaction;
IndexedDB must be available to preserve progress across visits.

## Validation and limitations

```sh
python tools/tito/smoke.py /path/to/tito.exe --output out/validation
```

The smoke test starts all six levels using the translated program, checks that
distance advances and each rendered capture contains image data, and replays
SDL touch events for left/right/jump/menu from independent fresh races. Traces,
BMP/PNG captures, and `results.json` are retained. These checks do not establish
complete playthroughs, collision equivalence, audio fidelity, or device support.

With `-DTITO_BUILD_CHECKS=ON`, `tito_progress_check ASSETS EMPTY_SAVE_DIR` checks
the recovered save subroutine and startup reload. For the Web storage check,
copy `tools/tito/check_storage.html` beside `tito.js` as `check-storage.html`,
serve the Web output, and open that page. It writes a temporary IDBFS probe,
reloads the page, verifies the bytes, and removes the probe.

The runtime also accepts `--headless --fast --frames N --test-level 1..6`,
`--trace FILE`, `--capture FILE.bmp`, and `--input FILE` for diagnostics. Controls
can be checked with letterboxing using `--size 1200 600`. Input
replays contain `frame button down` integer triples: buttons 1=left, 2=right,
3=jump/start, 4=menu, 10–15=levels. Frames start at 1. `down` is 1 to press,
0 to release. A release still works after the menu layout changes.

Animation speed uses the original engine's `speed / 25` step per SYNC, with its
endpoint/reset behavior. Arithmetic conversion follows the original truncation.
Lighting, fog, material transparency, and interpolated transforms are approximate.
The original program checks level 5 twice in its finish logic (source lines 547
and 550), with no equivalent level 6 finish condition; this behavior is preserved.
As a result, level 6 completion remains an original-program issue requiring a
separate gameplay change rather than an undocumented translation change.

## Credits and source

The original game and media are by Dimsdale & Kreozot United Games Manufacture;
the supplied documentation credits music to Synchaotica. The generated program
retains its provenance; this port does not replace the original authorship.
Game media and the original executable are not included in the source package.
SDL2 is provided under the zlib license.

`tools/tito/inspect_program.py` is an optional analysis tool requiring `pefile`,
`capstone`, and `unicorn`; these are not needed to build or run the prepared port.
Recovery executes no game code: Unicorn was used to inspect interpreter dispatch.
