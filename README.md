<p align="center">
  <img src="assets/icons/quickplayer.svg" alt="Quickplayer shutter logo" width="128" height="128">
</p>

# quickplayer

quickplayer (qplayer for short) is a media player with a live TinyScheme console. Drop a video into the window to play it. Press F12 to bring up the timeline and console while the video keeps playing. You can change the layout, define a function, or seek to a timestamp without restarting.

[Download pre-alpha packages](https://github.com/parallel-minds0/quickplayer/releases) · [Installation guide](BUILD.md#github-prereleases)

[Build from source](BUILD.md) with GNU Make on Windows or Linux x86_64. Cut, stitch and reorder clips from one source, then preview the sequence with audio.

## Desktop preview

Extract the whole folder. Launch quickplayer.exe on Windows or ./quickplayer on Linux. Linux requires a graphical session, a compatible glibc and the SDL2 and libmpv runtimes (libSDL2-2.0.so.0 and libmpv.so.2). Both archives include the standalone tinyscheme interpreter. Keep the assets folder and Scheme scripts beside the executable. The controls use window-resolution antialiased graphics with the bundled Lato font. Only run trusted scripts.

Drop a local video into the window to start playback with audio. Drop another file to replace it. Space restarts a finished video. The title shows elapsed time and duration. Closing the player or replacing the source discards the in-memory timeline. Desktop project saving and video export are still pending.

* Move the pointer to reveal the controls. They fade after 1.9 seconds of playback and stay visible while paused or under the pointer. Drag the seek bar to preview a time, then release to seek. Click the speaker or press M to mute and restore. Drag the volume slider to change level.
* Click the corner icon or press F for fullscreen. Escape exits fullscreen.
* F12 moves the same controls into the timeline or back over the picture. Playback shortcuts work in both layouts when the console has no keyboard focus.
* Drag panel corners inward to split. Drag dividers to resize. Drag a title strip to float a panel, or drop near an edge to dock. Escape cancels.
* Close the window to exit. The preview session stays in memory. Definitions, command history and UI changes last until you exit.

The host loads init.scm and desktop.scm at startup. Run quickplayer --self-test to test the window, keyboard and drag handling with synthetic SDL events. Success returns zero. For a headless Linux check, run `SDL_VIDEODRIVER=dummy make self-test` from the source directory.

## Edit a video with F12

Pause and scrub the labeled time ruler above the clips to choose a position. Click **Cut** or press C. The strip below the ruler shows the clips in playback order. Each block shows its number, source start and duration where space permits. Click a block to select it. Drag a block horizontally to set its start time. The preview shows the proposed start, keeping the point you grabbed under the pointer. Other clips stay put. Within a row, dropping over another clip uses the closest free position that fits. Clips on different rows can overlap. Escape cancels the drag. F12 returns to full-size playback of the same sequence.

Scroll up over the ruler or clip strip to zoom in around the time under the pointer. Scroll down to zoom out. Hold the middle mouse button over the ruler or clip strip and drag left to see later times or right to see earlier times. Escape cancels a pan. The ruler starts at zero and continues past the last clip. Drag a clip right to leave a gap. Gaps across all tracks play as black video and silence. The sequence ends at the last clip. Panning and zooming leave the playhead and volume alone.

Releasing the middle button records one view command. In Scheme, `(timeline-view! 22000 27000)` shows seconds 22 through 27 and `(fit-timeline!)` restores the full view. The viewer seek bar always covers the whole sequence.

### Stacked tracks

Use **+ Track** to add an empty row above the others, or **Duplicate** to copy the active row and all its clips. Drag a clip vertically to transfer it between tracks. The destination preview accounts for clips already on that row. Moving straight up or down preserves the start time if the space is free.

Tracks are numbered from the bottom. Click a row number, a clip, or empty space on a row to activate it. **Prev** and **Next** switch active rows when the stack is taller than the panel. **Raise** and **Lower** reorder the active track. **Remove empty** deletes an empty row. Cut, stitch and delete act on the active track. Undo and redo cover the whole stack.

At each time the highest occupied row supplies the picture. Gaps reveal the rows below. Overlapping rows mix the first audio stream from the loaded file into a limited stereo output at 48 kHz. The sequence ends at the last clip across all rows. All rows reference the same source. Dropping another file replaces the session.

Try this with a freshly loaded video longer than 12 seconds. The second clip starts on track 2 at four seconds, covering the picture on track 1 while both clips play.

    (cut! 8000)
    (add-track!)
    (transfer! 1 2 2 4000)
    (move-track! 2 1)

The arguments to `transfer!` are source track, clip number, destination track and start in milliseconds. The final call moves the upper track below the original. Inspect `tracks` for the stack, `active-track` for the selected row or `clips` for its contents. Use `(track! 1)`, `(duplicate-track!)` and `(remove-track! 2)` for the corresponding controls.

### Live edit commands

Every committed timeline edit runs as a live Scheme expression. The Scheme pane shows the call. Click the pane or press Tab, then use Up to recall and modify it. Redefining a command changes the corresponding GUI action. Playback controls and panel drags use this same mechanism. Pointer motion and drag previews do not fill the history.

| Action | Shortcut | Example Scheme call |
| --- | --- | --- |
| Split at the playhead | C | `(cut! 3500)` |
| Select clip 2 | Click a block | `(select! 2)` |
| Start clip 2 at seven seconds | Drag a block | `(place-clip! 2 7000)` |
| Join clips 1 and 2 | S | `(stitch! 1)` |
| Remove clip 2 and close the gap | Delete | `(delete-clip! 2)` |
| Undo or redo an edit | Ctrl+Z / Ctrl+Shift+Z or Ctrl+Y | `(undo!)` / `(redo!)` |

Clip numbers start at 1 within each track and update after each edit. `(cut!)` uses the current playhead. Explicit cut times and `(seek-ms! 3500)` use integer milliseconds on the edited timeline. The original `(seek 3.5)` uses seconds. Stitch joins the selected block with its right neighbor, or its left neighbor when the final block is selected. It closes any gap between the two blocks and preserves the order of their source ranges. The last remaining clip cannot be deleted.

For example, these commands leave a three-second gap after the opening four seconds. Use a freshly opened video longer than four seconds.

    (cut! 4000)
    (place-clip! 2 7000)

`(place-clip! index start-ms)` takes an exact start time and returns false if the placement overlaps a neighbor. The GUI resolves collisions before recording the command. The older `move-clip!` command takes a destination index and packs the active track together, removing its gaps. On a freshly opened video longer than eight seconds, these commands move the middle five seconds to the front and join them with the original opening.

    (cut! 3000)
    (cut! 8000)
    (move-clip! 2 1)
    (stitch! 1)

Inspect `clips` to see each block's start on the timeline followed by its source start and length pairs, all in milliseconds. Reordering and deleting rebuild libmpv's playback sequence and can briefly interrupt playback. The source file stays intact. A simple cut or a stitch between touching clips leaves the running decoder alone.

## Playback shortcuts

The desktop follows the [mpv 0.41 default bindings](https://github.com/mpv-player/mpv/blob/v0.41.0/etc/input.conf) for these actions. It does not load a personal input.conf.

| Action | Input |
| --- | --- |
| Pause or resume | Space, P, media play key or right-click on the picture |
| Toggle fullscreen | F or double-left-click on the picture |
| Exit fullscreen or quit | Escape exits fullscreen. Q quits the player. |
| Volume down / up | 9 / 0, slash / asterisk, keypad divide / multiply or vertical wheel |
| Toggle mute | M or the speaker button. Volume changes preserve mute. |
| Cycle audio track | # |
| Adjust audio delay | Ctrl with minus or plus, in 100 ms steps |
| Seek backward / forward | Left / Right for 5 seconds, Down / Up for 60 seconds, horizontal wheel for 10 seconds |
| Seek exactly | Shift with Left / Right for 1 second or Down / Up for 5 seconds |
| Previous / next frame | Comma / period |
| Previous / next chapter | Page Down / Page Up |
| Change speed | [ and ] adjust by a factor of 1.1, { halves, } doubles, Backspace resets |
| Subtitles | V toggles visibility, J cycles tracks, Shift+J cycles backwards, Ctrl+Left / Right seeks by subtitle |

Use unshifted letters unless Shift is specified. A single left-click on the picture leaves playback alone. The volume slider covers 0–100%. Keyboard and wheel steps are 2 percentage points and can boost volume up to 130%.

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

Times are seconds, speed ranges from 0.1 to 4, and volume ranges from 0 to 130. (mute) toggles and returns the mute flag. Use (duration), (position), (volume) or (mute). Playback commands are asynchronous. A position query immediately after a seek may still report the previous frame.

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

Run quickplayer --playback-test with an absolute path to a local video with audio longer than ten seconds. The hidden test window receives a simulated file drop at the Scheme event boundary and checks video pixels and audio output, then tests mouse scrubbing, REPL function definitions, seeking, playback, styling, layout changes, docked controls, cutting, moving, stitching, undo, deletion, gap playback and stacked audio mixing. Run tinyscheme controls-test.scm for the standalone control tests. The probe forces zero player volume. For a headless run without an audio device, prefix the command with `SDL_VIDEODRIVER=dummy QP_TEST_NULL_AUDIO=1`. This skips physical audio output. Windows includes libmpv from shinchiro/mpv-winbuild-cmake release 20261210. See mpv-GPL.txt.

## Interface icons

Add static icons as monochrome SVGs in `assets/icons/` with a 24×24 viewBox and lowercase, hyphenated names. In Scheme, `(icon! "play" ui-white x y 8.5)` centers the icon at `x y` with a size in layout units. The host uses the SVG alpha mask, applies the requested color and caches rendered sizes at window resolution. Keep changing geometry such as playheads, slider fills and ruler ticks procedural.

## License

quickplayer's original code is licensed under the [GNU General Public License, version 3 only](LICENSE) (GPL-3.0-only).

The bundled third-party files retain their own licenses. See the notices in vendor/tinyscheme, vendor/mpv, vendor/nanosvg, vendor/stb_truetype.h, assets and native. SDL2 and libmpv are separate build dependencies.
