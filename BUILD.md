# Building quickplayer

Use CMake 3.18+ and SDL2 development files. The application embeds TinyScheme. The separate generic interpreter has no window functions. Both use 65536 cells per segment and disable dynamic extension loading. All application scripts stay interpreted. The desktop host adds host-open, host-event, host-present and a bulk vector fill for the framebuffer.

## Windows x86_64

Use MinGW-w64 GCC and mingw32-make. Extract https://www.libsdl.org/release/SDL2-devel-2.30.11-mingw.tar.gz under build. Extract the generic mpv-dev archive below into build/mpv so libmpv.dll.a and libmpv-2.dll are directly inside it.

    cmake -S . -B build/cmake -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release "-DSDL2_DIR=$pwd/build/SDL2-2.30.11/x86_64-w64-mingw32/lib/cmake/SDL2"
    cmake --build build/cmake --parallel
    cmake --install build/cmake --prefix dist/quickplayer-windows-x86_64
    Compress-Archive dist/quickplayer-windows-x86_64 dist/quickplayer-windows-x86_64.zip -Force

## Linux x86_64

Use GCC or Clang with libsdl2-dev and libmpv-dev.

    cmake -S . -B build/linux-native -DCMAKE_BUILD_TYPE=Release
    cmake --build build/linux-native --parallel
    cmake --install build/linux-native --prefix dist/quickplayer-linux-x86_64
    tar -C dist -czf dist/quickplayer-linux-x86_64.tar.gz quickplayer-linux-x86_64

The initial Linux archive was cross-linked using Zig 0.13.0 Clang and LLD with Debian 12 libc and SDL2. It needs system SDL2 and libmpv.so.2. Run ./quickplayer --self-test and ./tinyscheme platform-test.scm in the extracted folder. Other architectures and OSes stop at a CMake stub.

## Source

TinyScheme 1.42 snapshot from https://deb.debian.org/debian/pool/main/t/tinyscheme/tinyscheme_1.42.svn.2020.06.04.orig.tar.xz
SHA256 95d1a25e4e8427bbd47a737b112a07f472224ea9ba59d682659450b61c476356

The vendored scheme.c corrects inverted integer checks on vector and string indexes, bounds the index before conversion and uses size_t for pointer alignment on Windows x64. Both runtime licenses ship with the application.

## Player runtime

Windows uses https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/20261210/mpv-dev-x86_64-20261210-git-afd386480c.7z
SHA256 9f7cb0c52e4e1297aa5ab2e33fe59273b81646a8d93b9361042d8d4c875d3af5

Headers are under vendor/mpv. Linux links the Debian 12 libmpv2 runtime. Keep the Windows DLL next to quickplayer.exe. The host presents video under the Scheme overlay at window resolution. libmpv owns audio and the clock.
Native drawing uses vendor/stb_truetype.h from https://github.com/nothings/stb and Lato Regular from https://github.com/google/fonts/tree/main/ofl/lato. Keep assets beside the application. controls.scm defines the shared playback widgets and layout. native/ink.h maps their drawing commands to the window resolution.
The embedded runtime also checks an optional opcode counter in Eval_Cycle during console evaluation. The standalone CLI does not use this guard. native/console.h handles SDL focus, text entry and the counter. repl.scm evaluates trusted input using the live global environment.
