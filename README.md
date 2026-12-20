<p align="center">
  <img src="assets/icons/quickplayer.svg" alt="quickplayer shutter logo" width="128" height="128">
</p>

# quickplayer

quickplayer (qplayer for short) is a media player with a live TinyScheme console. Drop a video into the window to play it. Press F12 to bring up the timeline and console while the video keeps playing. You can change the layout, define a function, or seek to a timestamp without restarting.

[Download pre-alpha packages](https://github.com/parallel-minds0/quickplayer/releases) · [Installation guide](BUILD.md#github-prereleases)

[Set quickplayer as your default media player](BUILD.md#default-media-player) on Windows or Linux. Portable builds support opt-in registration with `--register`.

[Build from source](BUILD.md) with GNU Make on Windows or Linux x86_64. Cut, stitch and reorder clips from one source, then preview the sequence with audio.

## Desktop preview

Extract the whole folder. Launch quickplayer.exe on Windows or ./quickplayer on Linux. Linux requires a graphical session, a compatible glibc and the SDL2 and libmpv runtimes (libSDL2-2.0.so.0 and libmpv.so.2). Both archives include the standalone tinyscheme interpreter. Keep the assets folder and Scheme scripts beside the executable. The controls use window-resolution antialiased graphics with the bundled Lato font. Only run trusted scripts.

Drop a local video into the window to start playback with audio. Drop another file to replace it. Space restarts a finished video. The title shows elapsed time and duration. Save a project to keep the current timeline and workspace.

* Move the pointer to reveal the controls. They fade after 1.9 seconds of playback and stay visible while paused or under the pointer. Drag the seek bar to preview a time, then release to seek. Click the speaker or press M to mute and restore. Drag the volume slider to change level.
* Click the corner icon or press F for fullscreen. Escape exits fullscreen.
* F12 moves the same controls into the timeline or back over the picture. Playback shortcuts work in both layouts when the console has no keyboard focus.
* In F12, click the icon and arrow at the left of any panel header to choose Video, Timeline, Scheme or Subtitles. Escape or click outside to dismiss. Multiple panels can show the same editor and share the session. Settings panes in older projects reopen as Video panes.
* **Edit** offers **Undo** (Ctrl+Z) and **Redo** (Ctrl+Y or Ctrl+Shift+Z) for timeline edits. **Edit → Preferences** opens a dialog without replacing a pane. Press Escape or click outside to close it.
* **Window → Fullscreen** toggles fullscreen (F). **Reset Workspace Layout** closes detached and floating panes and restores Video, Scheme and Timeline. Playback, edits, UI scale and the open project stay intact.
* In **Edit → Preferences**, adjust **UI scale** from 50% to 200% with the minus and plus buttons or choose a 50%, 100% or 200% preset. Click the displayed percentage to reset to 100%. The setting applies to every window and is saved in your user preferences.
* At 100%, larger windows show more workspace at a stable control size. The interface follows system DPI scaling where supported. Very small windows and dense layouts retain minimum pane dimensions. The UI scale does not change the video's resolution or the subtitle font scale.
* Drag a pane by its header past the outer edge of the workspace to pull it into its own desktop window. Release outside to keep it separate, or drag back over the F12 workspace. Move toward the desired side of a pane and release when the green **Dock** outline shows the placement. Escape cancels a header drag.
* To bring a separate window back later, drag its editor header into the workspace. The **Detach** menu shortcut also works and reserves the original slot. Closing an editor window returns the pane to the workspace. Closing the main window exits quickplayer.
* Hover just inside a tiled corner for the crosshair. Drag inward to split, or across a shared edge to join. The preview shows the merged area. Release to keep the editor you started in, or press Escape to cancel. Partial joins preserve the sections beyond the shared edge as separate panes. Minimum pane sizes still apply.
* The narrow gap between panes shows a resize cursor. Drag it to resize. Drag a title strip within the workspace to float a panel, or drop near an edge to dock.
* Close the main window to exit. Console definitions and history remain session-only.

The host loads init.scm and desktop.scm at startup. Run quickplayer --self-test to test the window, keyboard and drag handling with synthetic SDL events. Success returns zero. For a headless Linux check, run `SDL_VIDEODRIVER=dummy make self-test` from the source directory.

## Portable projects

Launching without a project always opens the player. Press **F12** to show the workspace. Its **File** menu stays above the panes when you split, merge or detach them. **New** (Ctrl+N) starts a blank workspace. **Open** (Ctrl+O) loads a project, and **Open Recent** lists the last six projects opened or saved on this computer. **Save** (Ctrl+S) asks for a name on first save. **Save As** (Ctrl+Shift+S) makes an independent copy. You can also drop the metadata file on the player or pass its path on the command line. The Linux file dialogs use Zenity.

Saving `Trip.qp.scm` creates a companion folder named `Trip.files` containing a copy of the video and any editable SRT cues. Keep both together when moving a project. The Scheme file stores data only, with relative asset names. Updated subtitles receive new numbered filenames. Repeated saves reuse the video copy. The first save and Save As require enough disk space for the complete source and may take time.

Each project remembers its viewer or workspace mode, splits, floating panes, detached editors, window positions and sizes, timeline and playhead. Reopening pauses playback. Closing or switching projects updates the layout and prompts about unsaved edits. UI scale stays a user preference. External playback-only tracks, undo history and console state are not packaged. **Export** is a disabled placeholder.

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
| Subtitles | U opens the track list, V toggles visibility, J cycles tracks, Shift+J cycles backwards, Ctrl+Left / Right seeks by subtitle |
| Subtitle timing | Z shows cues 100 ms earlier, X shows them 100 ms later |
| Subtitle size | G shrinks text, H enlarges it |

Use unshifted letters unless Shift is specified. A single left-click on the picture leaves playback alone. The volume slider covers 0–100%. Keyboard and wheel steps are 2 percentage points and can boost volume up to 130%.

## External subtitles

Press **U** in the player or workspace, or click **Subtitles** beside **Window**. The list shows embedded and external tracks. Click **Add subtitle** or drop a file to add and activate it. Click a row to switch, or use the arrow keys and Enter. Choose **Off** to disable subtitles. **Remove** or Delete detaches an external track from playback and keeps its file on disk. Embedded tracks stay in the list. Escape or U closes the list.

Place `film.srt` beside `film.mp4` for automatic discovery. To attach a different file, open the video first, then drop an SRT, VTT, ASS, SSA, SUB, IDX or SUP file on the window. For paired VobSub files, drop the IDX and keep the SUB beside it. quickplayer asks libmpv to select and show the track without reopening the video.

The console accepts `(add-subtitle! "C:/Movies/film.en.srt")`. Use `(reset-subtitles!)` to restore the default delay and scale. These settings can carry over to the next video. Manually added tracks belong to the current playback and may need to be added again after timeline edits reload the sequence. External cue times follow the playback clock and are not retimed for cuts.

### Editing subtitles

Open a video and choose **Subtitles** in a pane header. The editor reads a matching UTF-8 SRT beside the video. Drop another SRT to edit it instead. Embedded tracks and other formats support playback only. All subtitle panes share the same cues and selection.

* Click **+ Add** to start a two-second cue at the current playhead. Type the text and press Enter. Escape cancels the draft.
* Use **<** and **>** or click a row to select a cue. **Seek** jumps to its start. Enlarge the pane vertically to see more rows.
* Click **In** or **Out** to enter seconds with up to three decimal places, such as `72.350`. The end must follow the start. Click the text field to edit the caption.
* Editable cues appear in a purple lane above video clips in Timeline. Click a block to select it in Subtitles. Drag the middle to move it without changing its duration, or drag either edge to change the start or end. Release to apply, or press Escape to cancel. For narrow cues, zoom in with the mouse wheel over the lane. Middle-drag to pan.
* Ctrl+U clears a field. Shift+Enter inserts a line break, displayed as a vertical bar. Enter applies the edit and previews it in the video. Tab applies and moves to the next field. Escape cancels the current field.
* An asterisk marks unsaved changes. **Save copy** creates a numbered file next to the video, such as `film.mp4.edited-1.srt`. The Scheme console shows the full path. The source and earlier copies stay intact.

The editor accepts standard SRT timing lines such as `00:01:12,350 --> 00:01:14,350`, up to 10,000 cues, 4,096 bytes per cue and 8 MiB total. The pane uses the bundled Lato font, so some characters may appear as missing glyphs. Playback delay and size adjustments are separate from saved cue times and text.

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
