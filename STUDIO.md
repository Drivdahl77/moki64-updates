# 0.29.0 - Moki Studio, the multitrack recorder

Start menu > **Moki Studio**. Eight tracks to start (add more with **+ Track**, up to 32), play, record, overdub, mix, and save your songs.

## Start it with sound

```sh
bash run.sh
```

`run.sh` now gives MOKI 64 a sound card in QEMU: an Intel AC'97, wired to your computer's
speakers and its input (microphone or line in). The terminal says which sound system it used:

```
Sound: AC'97 card through PulseAudio. Moki Studio is in the start menu.
```

It picks PulseAudio (PipeWire provides that too), then PipeWire, ALSA, then SDL. Choose one yourself
with `MOKIE64_AUDIO=alsa bash run.sh` (or `pa`, `pipewire`, `sdl`), or turn sound off with
`MOKIE64_AUDIO=none`. Sound never stops MOKI 64 from starting: if QEMU will not start with it,
`run.sh` starts it again without, and Moki Studio says "No sound card" (editing, importing and
mixing down still work).

Start MOKI 64 as yourself, not with sudo, so QEMU can reach your sound.

## Recording your first track

1. Track 1 is armed already (its red **R**). Its meter (the thin line under it) moves when you make a
   sound, before you record anything. No movement? See "Trouble" below.
2. Press **Record** (the red dot) or the **R** key. You hear a one-bar count-in (four clicks), then
   recording starts. Press **Space** or **R** to stop.
3. Press **Space** to hear it. Stopping takes you back to where you started; **Shift+Space** stops
   where you are.
4. To overdub, click **R** on track 1 (to disarm it) and on track 2, then record again. You hear
   track 1 while you play the new part on track 2.

Every take is one undo step: **Ctrl+Z** takes it back, **Ctrl+Y** puts it back.

## The window

- **Top row:** go to start, play/stop, record, loop; the time (minutes:seconds and bar.beat); tempo
  (- and +, Shift for steps of 10); **Click** (metronome while playing); **Count-in** (one bar
  before recording); **Input: Line / Mic**; and the recording **Offset** (see below).
- **Second row:** New, Open, Save, Import, Mix down; Undo, Redo; Cut, Copy, Paste, Erase; Fade in,
  Fade out, Normalize; Loop it; zoom - and +.
- **Each track:** its name (double-click, or F2, to rename), **R** arm, **M** mute, **S** solo, the
  volume slider (-60 to +6 dB) and **Pan**. Ctrl+click a slider to put it back to 0 dB / centre.
  Tracks are mono recordings, but Pan sends them left/right in the stereo headphone/master output.
  If hard-left and hard-right tracks still sound centered, check that the computer's **Mono audio**
  accessibility setting is off and that the headphones are connected to a stereo output.
- **The timeline:** click the ruler to move the play position (Shift+drag along the ruler sets the
  loop). Drag across a track to select part of it; click to put the play position there. The mouse
  wheel scrolls; Ctrl+wheel zooms.
- **The bottom line:** messages; the sound card; how much audio is in memory; the master volume and
  the left/right output meters (green, yellow above -12 dB, red above -3 dB).

On narrower screens the buttons use short labels (Count, Line, Mix, Norm, Loop); they work the same.

## Editing

Select part of a track by dragging across it, then:

| Button | Key | Does |
| --- | --- | --- |
| Cut | Ctrl+X | copies the part, then silences it |
| Copy | Ctrl+C | copies the part |
| Paste | Ctrl+V | writes the copy at the play position (or the start of the selection), on the selected track |
| Erase | Delete | silences the part; with nothing selected, empties the whole track |
| Fade in / Fade out | | fades the part up from silence, or down to silence |
| Normalize | | makes the part (or the whole track) peak at -1 dB |
| Loop it | | loops the part; **Loop** (or L) turns looping on and off |

All of them can be undone (Ctrl+Z) and redone (Ctrl+Y).

## Songs and files

- **Save** (Ctrl+S) asks for a name the first time and saves to `B:\STUDIO\<name>\` (0.30.0; on
  `C:\STUDIO` only when B: is not there): one WAV file per
  track (`T1.WAV` ... `T32.WAV`, 48 kHz 16-bit mono) and `SONG.MST`, a small text file with the
  tempo, names, volumes, pans, mute/solo/arm, loop and offset. Saving again writes only the tracks
  that changed. Song names use letters, digits, spaces, - and _. B: holds 15 GB, and when you quit
  MOKI 64 a saved song is copied to Home > MOKI 64 > STUDIO on Linux (and to a USB stick, if one is
  plugged in), so back up that folder or B: itself to keep your songs safe.
- A song saved before 0.30.0 is in `C:\STUDIO`. It still opens; the next Save puts all of it on B:
  and leaves the old copy on C: for you to delete in Files when you are happy.
- **Open** (Ctrl+O) lists the songs on B: first, then those on C:, each marked with its drive. New (Ctrl+N) starts an empty song. Both ask first
  if there are changes that are not saved (the title bar shows `*`).
- **Bringing a WAV in from Linux (0.30.1):** put it in the folder **MOKI 64** in your Home folder
  (or a folder inside it), then start MOKI 64: it is copied onto B: at the same place
  (Home > MOKI 64 > Song.wav is `B:\Song.wav`). MP3, FLAC and the like become WAV when ffmpeg is
  installed. A USB stick works too (B:\USB). Files MOKI 64 itself wrote there are not copied back.
- **Import** (Ctrl+I) reads a WAV file from `B:\` or `C:\` into the selected track at the play
  position: 8, 16, 24 or 32-bit, or 32-bit float; mono, stereo or more (mixed to mono); any sample
  rate (converted to 48 kHz).
- **Mix down** (Ctrl+E) writes the whole song as one stereo WAV file, to `B:\<name>.WAV` when drive B:
  is there. B: is the FAT32 exchange disk (`exchange.img` next to your MOKI 64 data), so you can take
  the mix to your computer, or bring WAV files in the same way.
- Closing the window stops the sound but keeps the song: open Moki Studio again and it is all there.

## The recording offset

Your computer's sound system adds a little delay on the way out to the speakers and on the way back
in. If overdubs land late against what you heard, raise **Offset** (5 ms steps); takes are moved
that much earlier. A quick way to set it: arm a track, hold a microphone to the speaker with Click
on, record a few clicks, and raise the offset until the recorded clicks sit on the bar lines. The
offset is saved with the song.

## Music from a USB stick (0.29.2)

Plug the stick in before `bash run.sh`: its music is copied to B:\USB as WAV files. Import (and
Open WAV to master) show a list to click. Mix down to B:, and the file goes back to the stick when
you quit. All about it: USB-0.29.2.md.

## New in 0.34.2

- **Acoustic country and classic-rock drum kits.** Right-click the drum-style name to choose the
  built-in kit, Big Rusty or DRS Kit. Big Rusty and DRS Kit use the supplied stereo WAV recordings
  with separate soft, medium and hard velocity layers; cymbal tails are retained up to 11 seconds.
  The kit selection is saved with the song (about 18 MB RAM for Big Rusty or 11 MB for DRS; one kit
  is loaded at a time). Put the `DRUMKITS` folder from this project on B: as
  `B:\DRUMKITS` (on Windows, copy it into Documents\Moki Studio). Big Rusty is CC0. DRS Kit is
  CC BY 4.0; credit “Drum samples provided by DrumGizmo.org” wherever other credits are shown.
- **Country and classic-rock style choices:** Rock, Ballad, Shuffle, Country, Country two-step,
  Country train, Country shuffle, Country rock, Classic rock 60s, Classic rock 70s and Rock ballad.
  Older Pop/Funk/Reggae/Disco/Hip-hop/Jazz patterns remain readable in saved songs but are not
  offered as new selections.
- **Stereo headphone panning:** mono recording tracks remain mono, but their pan controls feed the
  stereo master. The Windows host and AC’97 output both send two-channel 48 kHz audio.

## New in 0.34.0

- **Drum machine** (press **D**, or click **Drums** at the top). Click **Drums are off** to turn
  them on, choose one of the country and classic-rock styles listed above, and press Space: the drums
  play with the song, while you record, and in Mix down. The drums follow the song's BPM. Older
  saved songs using other style numbers still open with their original patterns.
  - **The grid** shows one bar in 16 steps (sixteenth notes) for each drum: Kick, Snare, Hi-hat, Open
    hat, High tom, Low tom, Crash and Ride. Click a step for a hit, again for an accent (brighter),
    again for a soft hit (darker), again for nothing; the mouse wheel does it too, and right-click
    picks one. **Beat**, **Fill** and **Ending** switch between the style's three bars. A style you
    have changed shows a `*`; **Back to the style as it comes** undoes your changes.
  - **Fill every** 2, 4 or 8 bars (or Off) plays the fill on the last bar of each group, with a crash
    on the next one. **Bars** sets where the drums start and stop: with an end bar, **Ending** plays on
    it and playback stops after it; with "the end" they play for as long as the song plays.
  - **Volume** and **Swing** (0 straight, 100 a full shuffle) are sliders; **Human feel** moves each
    hit a few milliseconds and makes some a little softer, as a drummer plays (turn it off for an
    exact machine). The meter under Volume shows the drums alone.
  - **The sounds** are built in (made by Studio, like an '80s drum machine). Click a drum's name to
    hear it. Right-click it > **Use my own sound (WAV)...** to use a recording instead (up to 2
    seconds; silence at the start is cut so it lands on the beat), and **Built-in sound** to go back.
    Your sounds are saved with the song (DRUM1.WAV ... DRUM8.WAV in its folder).
  - On the tracks, a thin line under the ruler shows which bars the drums play (blue the beat, orange
    a fill, red the ending). Everything is saved with the song.
- **Tuner** (press **G**, or click **Tuner**). Play one string and let it ring: the note, a needle
  from 50 cents flat to 50 cents sharp (green within 3 cents), "tighten" or "loosen", the frequency
  and which guitar string it is in standard tuning. **Listen to** picks In 1+2, In 1 or In 2 (your
  Scarlett's inputs); **A4 = 440 Hz** can be set from 430 to 450 (click it for 440 again).
- **Punch-in recording** (**Punch** at the top, or **P**). Highlight the part of a track to re-record
  (drag across it), arm the track and press Record: Studio plays one bar before the highlight so you
  can come in, records only inside the highlight, and stops a bar after it. Everything outside the
  highlight is kept exactly. Ctrl+Z puts the old take back. Press Punch again to record normally.
  (0.34.1) While it records, you do not hear the old take on that track - only in the bar before
  and the bar after. The same goes for any recording over an old take: the armed track is quiet
  from where the new take starts.
- The Studio window is at least 940 pixels wide now (was 840), to fit Punch, Drums and Tuner.

## New in 0.33.0

- **Auto-tune** (0.33.2; it replaced 0.33.0's note editor). Press **U**, or right-click a track's
  name > Auto-tune... Studio listens to the track and shows its pitch on a grid of note names:
  **grey** is how you sang it, the **coloured line** is where tuning will put it - nothing changes
  until you press **Tune**. Set it up:
  - **Key**: the arrows pick C, C#, D...; **Major**, **Minor**, or **All** (every half step).
    **Guess the key** listens and picks one (it is a guess: if you know the key, set it).
  - **Speed**: how fast a note is pulled in. Low (natural, gentle) keeps your slides and vibrato
    and only straightens held notes; 100 is the instant, robotic "auto-tune" sound. 50 is natural.
  - **Strength**: how much of the way to the note (100% all the way, 50% half way).
  - Drag across the picture to highlight just a part; **Tune the highlight** (or **Tune the whole
    track** with nothing highlighted). Space to listen; **Ctrl+Z** puts it back as sung.
  The settings are saved with the song. It works on one voice or one instrument line at a time.
- **Insert time**: right-click the ruler or the tracks > Insert time here (all tracks)..., type how
  much ("1 bar", "2 beats", "1.5 s"); every track gets that much silence there and the rest slides
  later. Ctrl+Z takes it out again.
- **Shift+click** on the tracks stretches the highlight to where you click (from the highlight, or
  from the play position). Right-click > **Highlight to the end** highlights from there to the end
  of the song.
- **Whole tracks**: right-click a track's name > **Copy track** or **Cut track**, then right-click
  another track's name > **Paste track** - in this song or **in another song** (open it, then paste).
  It brings the sound, the name, volume, pan and effects. Ctrl+Z takes the sound back off.
- **Which input each track records**: the chip under the FX button says **In 1+2**, **In 1** or
  **In 2**; click it to change (or right-click the name). With a Focusrite Scarlett 2i2 (or any
  two-input box), put the vocal mic on input 1 and the guitar on input 2, arm two tracks, and record
  both at once, each on its own track. Saved with the song.
- **Drive buttons** above the file list in Import and Mix down: click B:, C:, D:... to jump there.
- **MP3s** (and M4A, AAC, WMA, FLAC) in Import on Windows (MOKI 64 already turns them into WAVs
  when they come from Linux or a USB stick).
- **Arrow keys in text boxes**: Left and Right move the cursor, Home and End jump, Delete takes out
  the letter after the cursor, and typing goes in where the cursor is.

## New in 0.32.0

- **Tracks keep their size.** Eight tracks fill the window; from the ninth on, each stays as tall
  and the tracks **scroll**: a scroll bar to the right of the lanes (drag it, click it, or turn the
  wheel over it), the wheel over the track names, or Up/Down.
- **The mouse wheel works on every control**: a track's volume and pan, the master, BPM, the
  recording offset, the zoom buttons, and every effects and mastering slider. Shift moves faster.
- **Right-click menus.** On a track's name: Rename, Effects, Erase this track, **Remove this track**
  (the ones below move up; if it has a recording, Studio asks first), Add a track. On the tracks or
  the ruler: Cut, Copy, Paste, Erase, **Remove time**, **Trim start**, Loop it, **Song starts here**,
  **Song ends here**, Clear start and end. On any slider: back to where a new song has it.
- **Remove time** (Shift+Delete, or the menu): highlight a stretch, and it is taken out of **every
  track at once**; everything after it slides back, still in line. Ctrl+Z puts it all back.
- **Trim start** (menu): takes out the silence before the first sound on any track, so the song
  starts at bar 1.
- **Song start and end markers** (menu): a green Start and a red End flag on the ruler; what is
  outside them is shaded. Home goes to the start marker (press it again for the very beginning),
  and **Mix down covers only start to end**. They are saved with the song.
- **Spectrum analyzer**: 31 bars of lights along the bottom of the mastering page (Tab), a third
  of an octave each from 20 Hz to 20 kHz, showing what leaves the studio, with peak caps. It needs
  a window at least about 740 pixels tall; a smaller one shows the rack without it.

## Moki Studio for Windows (0.31.0)

The same Studio runs on Windows 10 and 11. On Linux, in the MOKI 64 folder, run
`bash build-windows.sh` (the first time it installs the Windows compiler, mingw-w64, and asks for
your password). It makes **MokiStudio.exe** in Home > Moki Studio for Windows: copy it to the
Windows computer and double-click it. There, B: is the **Documents > Moki Studio** folder (songs in
STUDIO, mixes beside it), sound goes through Windows' default speakers and microphone, and other
drive letters (C:\, D:\) are the real drives, for Import. windows/README-Windows.txt has the rest.

## Track effects (0.29.9)

Click **FX** on a track (next to R, M and S), or press **F**, to open that track's effects page.
F, Esc or **Back to tracks** closes it; the arrows at the top step to the track before or after.

- **Gate** cuts hiss and hum between notes: below the Threshold the track goes quiet, closing over
  the Release time. The light shows Open or Shut while it plays.
- **EQ**: Low (a shelf at 100 Hz), Mid (a bell, its frequency from 150 Hz to 7 kHz) and High (a
  shelf at 8 kHz), each +-12 dB.
- **Compressor** evens out the level: Threshold, Ratio, Attack, Release and Makeup gain; "Cut by"
  shows how much it is turning the track down.
- **Sends**: how much of the track goes to the Reverb and the Delay. They come after the track's
  volume fader, so turning the track down turns its reverb down too.
- **Reverb** and **Delay** are shared by every track (one of each, like a mixing desk): Room, Hall or
  Plate with Decay, Tone, Pre-delay and Level; the delay's Time is a note length that follows the
  song's BPM, bouncing left and right, with Repeats, Tone and Level.

Gate, EQ and Compressor each have an On button; a new song has them off and the sends at 0, so
nothing changes until you turn something on. The FX button lights up on tracks that use effects.
What you record stays dry: effects are heard on playback and in Mix down, which runs 4 seconds
past the end of the song when reverb or delay is in use, so the tail is not cut off. The effects
are saved with the song. **Clear this track** turns all of its effects off.

## Mastering (0.29.1)

Press **Tab** for the mastering rack: EQ, 3-band compressor, limiter, loudness meters, presets and
Match loudness. It works on the stereo mix, on playback and on Mix down. **Open WAV to master**
brings in a finished stereo mix. All about it: MASTERING-0.29.1.md.

## Keys

| Key | Does |
| --- | --- |
| Space / Shift+Space | play or stop (and go back) / stop here |
| R | record or stop |
| Home / End | go to the start / the end of the song |
| Left / Right | back / forward one beat (Shift: one bar) |
| Up / Down | select the track above / below (the tracks scroll to keep it in view) |
| T | add a track (0.29.7), up to 32 |
| A, M, S | arm, mute, solo the selected track |
| F2 | rename the selected track |
| L | loop on or off |
| C | metronome (click) on or off |
| + / - | zoom in / out |
| Ctrl+Z / Ctrl+Y | undo / redo |
| Ctrl+X, C, V | cut, copy, paste |
| Ctrl+A | select the whole selected track |
| Delete | erase the selection |
| Ctrl+S, O, N | save, open, new |
| Ctrl+I, Ctrl+E | import a WAV, mix down |
| Esc | stop; or clear the selection; or close a question |
| Left/Right, Home/End, Delete in a text box | move the cursor, jump, delete forward (0.33.0) |
| Tab | the tracks or the mastering rack (0.29.1) |
| F | the selected track's effects page, and back (0.29.9) |
| U | auto-tune for the selected track, and back (0.33.2) |
| D | the drum machine, and back (0.34.0) |
| G | the tuner, and back (0.34.0) |
| P | punch-in on or off (0.34.0) |
| Shift+click | stretch the highlight to here (0.33.0) |
| Shift+Delete | remove the highlighted time from every track (0.32.0) |
| B | mastering on and off, to compare (0.29.1) |

## Limits

- 8 to 32 mono tracks (0.29.7: a new song has 8; **+ Track**, above the track names, or T adds one),
  48 kHz, 16-bit; up to 10 minutes per track. Each track is mono (one microphone, one instrument);
  Pan places it left or right and the mix is stereo. A stereo WAV brought in is folded to one track.
- With more tracks than fit, the tracks scroll: the mouse wheel over the track names (or Shift+wheel
  over the lanes), or Up/Down. "Track 5 of 20" above the names says where you are.
- Audio is kept in memory: about 5.5 MB per track-minute. MOKI 64's page pool is the first 1 GB of
  memory, which leaves room for well over an hour of track-minutes in all. Moki Studio always leaves
  32 MB for the rest of MOKI 64, and stops recording (keeping the take) if memory runs out. The
  bottom line shows how much it is using.
- Songs go on B: (15 GB, about 40 hours of track-minutes). Drive C: holds only 128 MB, about 22
  track-minutes, and is used for songs only when B: is missing.
- Playback and recording run while MOKI 64 is busy for up to a third of a second; longer (a very
  slow computer, or no KVM) makes a gap, counted on the bottom line. A gap while recording stops the
  recording and keeps what was recorded.
- There is no live monitoring of the input through the speakers (listen to yourself directly), and
  no effects on single tracks or MIDI yet (the mix has the mastering chain since 0.29.1).

## Trouble

| What happens | What to do |
| --- | --- |
| "No sound card" | Look at what `run.sh` printed about sound. `qemu-system-x86_64 -audiodev help` should list pa, pipewire, alsa or sdl; if it lists none, install your system's QEMU audio support. Or try `MOKIE64_AUDIO=sdl` or `alsa`. |
| The meter does not move | Is a track armed? Try **Input: Mic** / **Input: Line**. Check your computer's input device and level (e.g. `pavucontrol`, Recording tab, while MOKI 64 runs). |
| Overdubs are late | Raise **Offset**; see above. |
| Gaps in the sound | Make sure KVM is used (run.sh says so); close other busy windows in MOKI 64 while recording. |

## How it is built

MOKI 64 does not have user-mode programs yet: every program, from Wordsmith to the Calculator, is
part of the kernel image. Moki Studio keeps to its own folder and reaches the rest of MOKI 64
through a few marked lines:

```
apps/studio/engine.hpp     tracks, mixer, editing, undo, WAV and song files (no hardware, no floats)
apps/studio/master.hpp     the mastering chain and loudness meter (0.29.1; whole numbers only)
apps/studio/mastering.inc  the mastering rack on screen (0.29.1)
apps/studio/ac97.hpp       the AC'97 sound card driver (bus-master DMA rings, polled)
apps/studio/platform.inc   what it needs from MOKI 64: ports, PCI, memory pages, files on C: and B:
apps/studio/studio.inc     the window, the transport, the desktop hooks
apps/studio/icon.hpp       the icons (made by scripts/make_studio_icon.py)
scripts/studio_audio.py    gives QEMU the sound card
```

Hooks: `kernel/main.cpp` (1 include), `kernel/desktop.inc` (the window's id, the two includes and
one line in each place every program is listed), `kernel/start_menu.inc` (the menu item; rows are
30 px on screens under 600 px tall so twelve programs still fit 640x480), `scripts/run.py` (sound).
When MOKI 64 gains user-mode programs, apps/studio is the part that moves out; platform.inc is the
part that changes.

The kernel has interrupts masked, so the driver polls: the card plays and records through rings of
32 buffers (a third of a second) by itself, and the desktop loop refills and empties them. Play and
record start on the same instant, so recorded frame *k* is exactly played frame *k*; the offset
covers the computer's own delays.

Host tests, no VM needed: `sh test-studio.sh` (the engine, the driver against a simulated AC'97
card, and the whole window against the simulated card: recording, overdubs with count-in, editing,
undo, save and open, import, mixdown and playback, checked sample by sample; screenshots go to
`build/studio-shots/`).

Roll back with `bash rollback-to-0.28.9.sh`.


## Mix down in 16, 24 or 32 bits (0.35.0)

In the Mix down file list, the button at the top right (left of "Up a folder") says **Save as 16-bit**. Click it to change to **24-bit**, then **32-bit**, then back to 16. The choice is saved with the song. 16-bit is the default.

- 24-bit and 32-bit keep the extra detail from the mastering chain, which 16-bit rounds away. The dither switch only applies to 16-bit.
- A 32-bit file holds the same 24 bits of detail as the 24-bit one, but as 32-bit whole numbers.
- The files are 1.5 times (24-bit) and 2 times (32-bit) the size of 16-bit.
