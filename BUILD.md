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

Use the MSYS2 UCRT64 shell with GNU Make, GCC and standard Unix shell utilities. Extract https://www.libsdl.org/release/SDL2-devel-2.30.11-mingw.tar.gz under build. Extract the generic mpv-dev archive below into build/mpv so libmpv.dll.a and libmpv-2.dll are directly inside it.

    make -j CC=gcc
    make CC=gcc test self-test

The release workflow also copies vulkan-1.dll and its license from mingw-w64-ucrt-x86_64-vulkan-loader because libmpv imports it at startup. To archive it from PowerShell, run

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

## GitHub prereleases

[GitHub Releases](https://github.com/parallel-minds0/quickplayer/releases) carries x86-64 builds. Pre-alpha builds are experimental. Verify downloads with the attached `SHA256SUMS` using `sha256sum` or PowerShell `Get-FileHash`. Packages and the Windows installer are unsigned.

| Download | Installation |
| --- | --- |
| Fedora 44 RPM | `sudo dnf install ./quickplayer-*.rpm` |
| Ubuntu 24.04 DEB | `sudo apt install ./quickplayer-*.deb` |
| AppImage | `chmod +x quickplayer-*.AppImage` then run it. Use `--appimage-extract-and-run` if FUSE is unavailable. |
| Flatpak | `flatpak install --user ./quickplayer-*.flatpak` then `flatpak run io.github.parallel_minds0.quickplayer`. Uses the Flathub Freedesktop 25.08 runtime and read-only host file access for dropped media. |
| Linux tar.gz | Extract the directory and run `./quickplayer` inside it. Install SDL2 and libmpv 0.38 or newer. Built on Ubuntu 24.04. |
| Windows ZIP | Extract all files together and launch `quickplayer.exe`. |
| Windows setup.exe | Run the per-user installer. Launch quickplayer from Start and uninstall through Windows Settings. |

### Default media player

The Windows installer registers quickplayer for the current user. Open **Settings → Apps → Default apps**, search for **quickplayer**, then choose the audio and video types you want it to open. DEB, RPM and Flatpak install a desktop entry for Linux default applications and **Open With**. Neither platform changes existing defaults automatically.

For portable builds, put the files in their permanent location first. From that folder run `.\quickplayer.exe --register` in Windows PowerShell, `./quickplayer --register` in the extracted Linux folder, or `./quickplayer-*.AppImage --register` for an AppImage. Use the same command with `--unregister` before moving or deleting a portable copy. Registration is per user. Linux launchers use the shutter icon, but the file manager may display a generic icon for the AppImage file itself.

### Packaging

Run the **Packages** workflow manually to test a version without publishing. To release a tested commit, push a tag such as `v0.0.1-pre-alpha.3`. The workflow builds all formats, runs the Scheme and desktop checks, and publishes a GitHub prerelease with checksums only after every build job passes. Increment the final number for the next pre-alpha. RPM and DEB versions use a tilde so they sort before the corresponding stable release.

For a local build start from a clean checkout. Run `make rpm` with rpm-build on Fedora, `make deb` with dpkg-deb on Ubuntu, or `make tar` on Linux. `make portable` builds both AppImage and Flatpak using the linuxdeploy executable at build/linuxdeploy and a user Flatpak installation with Flathub configured. It installs the Flatpak for testing. For Windows use the MSYS2 build above, Inno Setup 6 and PowerShell with VERSION and RUNNER_TEMP set as in the workflow. Outputs go to dist/release. Override VERSION for local builds, for example `make tar VERSION=0.0.1-pre-alpha.2`.
