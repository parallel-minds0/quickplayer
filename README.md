# quickplayer

quickplayer (qplayer for short) is a media player with a live TinyScheme console. Drop a video into the window to play it. Press F12 to bring up the timeline and console while the video keeps playing. You can change the layout, define a function, or seek to a timestamp without restarting.

[Build from source](BUILD.md) on Windows or Linux x86_64. This is a playback and workspace preview. Video cutting and export are still in development.

## Desktop preview

Extract the whole folder. Launch quickplayer.exe on Windows or ./quickplayer on Linux. Linux requires a graphical session, glibc 2.34+ and the SDL2 and libmpv runtimes (libSDL2-2.0.so.0 and libmpv.so.2). Both archives include the standalone tinyscheme interpreter. Keep the assets folder and Scheme scripts beside the executable. The controls use window-resolution antialiased graphics with the bundled Lato font. Only run trusted scripts.

Drop a local video into the window to start playback with audio. Drop another file to replace it. Space restarts a finished video. The title shows elapsed time and duration. Editing and export of decoded frames are still pending.

* Move the pointer to reveal the controls. They fade after 1.9 seconds of playback and stay visible while paused or under the pointer. Drag the seek bar to preview a time, then release to seek. Click the speaker or press M to mute and restore. Drag the volume slider to change level.
* Click the corner icon or press F for fullscreen. Escape exits fullscreen.
* F12 moves the same controls into the timeline or back over the picture. Space pauses and resumes. Left and Right seek one second. Click the viewer to toggle playback.
* Drag panel corners inward to split. Drag dividers to resize. Drag a title strip to float a panel, or drop near an edge to dock. Escape cancels.
* Close the window to exit. The preview session stays in memory. Definitions, command history and UI changes last until you exit.

The host loads init.scm and desktop.scm at startup. Run quickplayer --self-test to test the window, keyboard and drag handling with synthetic SDL events. Success returns zero. Linux was cross-built and still needs a runtime check.

## Live Scheme console

Press F12, then click the Scheme pane or press Tab. Press Enter to evaluate a line. Escape or Tab gives the keyboard back to the viewer. F12 always switches layouts. The console keeps its draft and definitions across switches.

Try these one line at a time after dropping a video.

    (help)
    (pause)
    (seek 15)
    (speed 0.75)
    (volume 40)
    (play)
    (define (back n) (seek (max 0 (- (position) n))))
    (back 5)

Times are seconds, speed ranges from 0.1 to 4, and volume ranges from 0 to 100. Use (duration), (position), (volume) or (mute). Playback commands are asynchronous. A position query immediately after a seek may still report the previous frame.

    (accent! 255 160 75)
    (hide! 'clock)
    (show! 'clock)
    (layout! 60 70)
    (reset-ui!)

The two layout arguments are video width and upper row height as percentages. This helper needs the original three-pane arrangement. Reset restores those panes, the accent and hidden controls, discarding custom splits and floating windows. Widget names are play, clock, sound, volume, full and seek. For lower-level changes you can redefine procedures or change a live binding such as (set! ui-white (rgb 225 235 255)).

Up and Down recall commands. Home, End, arrows, Backspace and Delete edit input. Ctrl+V pastes without running, Ctrl+U clears input, Ctrl+L clears output, and Page Up or Page Down scrolls. Input is limited to one line of 1024 ASCII characters. Multiple forms on one line return the last result.

Only evaluate trusted Scheme. The console runs inside the player and has access to files and application internals. A desktop instruction limit catches many runaway loops. It cannot prevent blocking native calls, memory exhaustion or changes that break a later redraw. Restart to restore the bundled code. The console does not automatically save definitions or edits.

Run tinyscheme repl-test.scm from the release folder for standalone console checks. The desktop self-test also drives text input and recovers from an infinite loop.

## Scheme examples

Run TinyScheme from this directory with its standard initialization file. To exercise generated frames, evaluate (load "session-demo.scm"). This writes viewer.ppm, editor.ppm and example-project.scm in the current directory, replacing existing files with those names.

Load quickplayer.scm alone to use the session API. Times are in milliseconds.

    (define s (qp-new "clip.mp4" 10000 320 180))
    (qp-tick! s 2000)
    (qp-key! s 'f12)
    (qp-trim! s 1000 5000)
    (qp-save! s "clip-project.scm")
    (define restored (qp-open "clip-project.scm"))

The path identifies the source. The caller provides frames and elapsed time. F12 and Space are symbolic events. The trim range loops from its inclusive start to its exclusive end. Unsaved changes disappear when the interpreter exits. Only open trusted project data with qp-open.

The demo uses generated frames. The REPL panel is a placeholder. The standalone interpreter runs without the desktop host. qp-export-frame! writes a single PPM image.

## Platform layer

Start TinyScheme with its standard initialization file in the inner quickplayer directory. At the interactive prompt, enter these expressions separately.

    (load "platform-demo.scm")
    (qp-demo #f)

Use (qp-demo #t) for ANSI true color on a compatible terminal. The plain text mode works without escape sequences. Allow at least 61 columns and 22 rows. Both modes display a generated stripe in a 60 by 18 grid. Enter one command per line.

    (tick 2000)
    f12
    (trim 1000 3000)
    (tick 500)
    (down 180 7)
    (move 111 55)
    (up 111 55)
    f12
    quit

The pointer coordinates use the 240 by 135 logical buffer. This example floats the console panel. Space toggles playback, escape cancels a drag and undo restores the previous trim. Type the words in lowercase. Input blocks until you submit a Scheme datum. Only tick advances time. Quit returns the session to the caller.

For tests, evaluate (load "platform-test.scm") from a fresh interpreter. No files are written.

### Driver interface

Load platform.scm instead of quickplayer.scm to include the drivers. Use (qp-driver name next present close) with a symbol and three procedures. next takes no arguments and returns one event. present receives a borrowed RGB buffer, which may be overwritten on the next paint. close takes no arguments and runs once on normal shutdown. Use (qp-run! driver session frame) for the blocking loop or (qp-step! driver session frame event) for an existing host loop. The latter returns false on shutdown. Send (redraw) initially when stepping manually.

Events are Scheme lists. The driver supplies (tick milliseconds) with nonnegative elapsed time, (key f12), (key space), (key escape), (key undo), (down x y), (move x y), (up x y), (trim start end), (redraw) or (quit). EOF also closes the driver. For a stretched viewport use (qp-pointer fb kind x y width height) to convert a display position into a pointer event. Subtract any letterbox margins first. The framebuffer stays at its original logical size.

The plain driver uses standard text ports. The color driver requires ANSI true color. Neither requires OS-specific application code. Windows, Linux and macOS are portability targets. The SDL2 host provides a desktop window, timer and input. The desktop player uses libmpv for audio and video. The standalone Scheme demos use generated frames.

## Playback test

Run quickplayer --playback-test with an absolute path to a local video with audio longer than ten seconds. The hidden test window receives an SDL file-drop event and checks video pixels and audio output, then tests mouse scrubbing, REPL function definitions, seeking, playback, styling, layout changes and the docked controls. Run tinyscheme controls-test.scm for the standalone control tests. Only this test uses zero player volume. Windows includes libmpv from shinchiro/mpv-winbuild-cmake release 20261210. See mpv-GPL.txt.

## License

quickplayer's original code is licensed under the [GNU General Public License, version 3 only](LICENSE) (GPL-3.0-only).

The bundled third-party files retain their own licenses. See the notices in vendor/tinyscheme, vendor/mpv, vendor/stb_truetype.h, assets and native. SDL2 and libmpv are separate build dependencies.
