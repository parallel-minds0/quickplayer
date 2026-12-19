# Building quickplayer

Run GNU Make from the directory containing the Makefile. The compiler target selects Linux or MinGW-w64 Windows on x86_64. Both executables use the vendored TinyScheme with 65536 cells per segment and dynamic extension loading disabled. Application scripts stay interpreted.

## Linux x86_64

Install GCC or Clang, GNU Make, pkg-config, SDL2 and libmpv development files. On Fedora use

    sudo dnf install gcc make pkgconf-pkg-config sdl2-compat-devel mpv-devel

On Debian or Ubuntu use

    sudo apt install build-essential pkg-config libsdl2-dev libmpv-dev

Build, check and launch with

    make -j
    make test
    make self-test
    make run

For a headless desktop test use `SDL_VIDEODRIVER=dummy make self-test`. This exercises the hidden window and injected events. Check visible rendering and audio separately.

The portable directory needs the system SDL2 and libmpv runtimes. To archive it, run

    tar -C dist -czf dist/quickplayer-linux-x86_64.tar.gz quickplayer-linux-x86_64

## Windows x86_64

Use the MSYS2 MinGW64 shell with GNU Make, GCC and standard Unix shell utilities. Extract https://www.libsdl.org/release/SDL2-devel-2.30.11-mingw.tar.gz under build. Extract the generic mpv-dev archive below into build/mpv so libmpv.dll.a and libmpv-2.dll are directly inside it.

    make -j CC=gcc
    make CC=gcc test self-test

The bundle includes both runtime DLLs. To archive it from PowerShell, run

    Compress-Archive dist/quickplayer-windows-x86_64 dist/quickplayer-windows-x86_64.zip -Force

## Development

`make` refreshes scripts, assets and notices in the platform bundle under dist. `make test` builds only the standalone interpreter and runs the platform, controls, timeline, track and console checks against the source scripts. `make self-test` builds the full bundle and runs the desktop checks. See README.md for the playback test.

`make clean` removes the selected platform's objects and bundle. Run it before switching compiler flags or packaging after deleting source files. For a debug build use `make -j CFLAGS="-O0 -g"` after cleaning.

## Source

TinyScheme 1.42 snapshot from https://deb.debian.org/debian/pool/main/t/tinyscheme/tinyscheme_1.42.svn.2020.06.04.orig.tar.xz
SHA256 95d1a25e4e8427bbd47a737b112a07f472224ea9ba59d682659450b61c476356

The vendored scheme.c corrects inverted integer checks on vector and string indexes, bounds the index before conversion and uses size_t for pointer alignment on Windows x64. It also initializes the end-of-file cell type before evaluation. Both runtime licenses ship with the application.

## Player runtime

Windows uses https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/20261210/mpv-dev-x86_64-20261210-git-afd386480c.7z
SHA256 9f7cb0c52e4e1297aa5ab2e33fe59273b81646a8d93b9361042d8d4c875d3af5

Headers are under vendor/mpv. Linux links the Debian 12 libmpv2 runtime. Keep the Windows DLL next to quickplayer.exe. The host presents video under the Scheme overlay at window resolution. libmpv owns audio and the clock.
Native drawing uses vendor/stb_truetype.h from https://github.com/nothings/stb and Lato Regular from https://github.com/google/fonts/tree/main/ofl/lato. Keep assets beside the application. controls.scm defines the shared playback widgets and layout. native/ink.h maps their drawing commands to the window resolution.
The embedded runtime also checks an optional opcode counter in Eval_Cycle during console evaluation. The standalone CLI does not use this guard. native/console.h handles SDL focus, text entry and the counter. repl.scm evaluates trusted input using the live global environment.

## Gap playback asset

`assets/gap.webm` is a generated black VP8 picture with silent stereo Opus audio. The bundle includes it automatically. Scheme uses at most 120 seconds per segment, leaving a small margin before the end. GStreamer is only needed to regenerate the asset.

    gst-launch-1.0 -q webmmux name=m ! filesink location=assets/gap.webm videotestsrc pattern=black num-buffers=601 ! video/x-raw,width=32,height=18,framerate=5/1 ! vp8enc deadline=1 keyframe-max-dist=5 ! queue ! m. audiotestsrc wave=silence num-buffers=6010 samplesperbuffer=960 ! audio/x-raw,rate=48000,channels=2 ! opusenc frame-size=60 ! queue ! m.

## Stacked playback

Use mpv 0.38 or newer with the FFmpeg amix, alimiter and aformat filters for overlapping audio. The host passes a file-local lavfi-complex option to loadfile. tracks.scm builds the visible video sequence and separate audio timelines. Empty tracks and non-overlapping edits use a single sequence.

## SVG rendering

The host builds the bundled [NanoSVG headers](https://github.com/memononen/nanosvg/tree/239e102ec2c691f2902e20ace2ed36ee4a35cfe6) directly. No additional system package is required. See `vendor/nanosvg/LICENSE.txt`.
