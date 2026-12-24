MOKI STUDIO FOR WINDOWS
=======================

The same Moki Studio as in MOKI 64 - 8 to 32 tracks, track effects, mastering - as a
Windows program. It runs on Windows 10 and 11 (64-bit). The application is one executable; the optional
acoustic drum libraries are supplied as a separate DRUMKITS folder.

STARTING IT
  Double-click MokiStudio-10.exe. The first time, Windows may show "Windows protected your PC"
  because the program is not signed by a company: click "More info", then "Run anyway".
  You can put MokiStudio-10.exe anywhere (the Desktop is fine) and make a shortcut to it.
  For the acoustic country/rock drum kits, copy the supplied DRUMKITS folder into
  Documents\Moki Studio\DRUMKITS (the folder must be beside STUDIO, not inside a song).

WHERE YOUR FILES GO
  Moki Studio makes a folder called "Moki Studio" in your Documents folder. Inside Studio
  that folder is called B:\ , just as B: is in MOKI 64:
    Songs           Documents\Moki Studio\STUDIO\<song name>\
    Mix down        Documents\Moki Studio\<song name>.WAV
  To bring a WAV into a track: Import (Ctrl+I), then pick it from B:\ (Documents\Moki Studio),
  or type another folder such as C:\Users\ to look elsewhere on the computer.
  (0.33.0) Click the drive buttons above the list (B:, C:, D:...) to jump to a drive. MP3,
  M4A, AAC, WMA and FLAC files are listed too and are turned into a track when you pick one.
  Songs from MOKI 64 work too: copy a song's folder (from Home > MOKI 64 > STUDIO on Linux)
  into Documents\Moki Studio\STUDIO.

SOUND
  Moki Studio plays through Windows' default speakers and records from Windows' default
  microphone or line input (Settings > System > Sound chooses them). The "Input: Line/Mic"
  button does nothing on Windows.
  Two inputs (a Focusrite Scarlett 2i2 or similar): choose the Scarlett as the default input in
  Windows. Each track's In chip (under FX) picks In 1, In 2 or In 1+2, so a mic on input 1 and
  a guitar on input 2 can be recorded at once onto two armed tracks.
  If recording gives silence, open Settings > Privacy > Microphone and turn on
  "Allow desktop apps to access your microphone".
  If a new take sits a little late against the others, use the "Offset" box (- and +) at the
  top, the same as in MOKI 64. For headphone panning, select a stereo playback device in
  Windows Settings > System > Sound and keep Settings > Accessibility > Audio > Mono audio off.

DRUMS, TUNER AND PUNCH-IN (0.34.2)
  Drums (or D): a drum machine that plays with the song. Right-click the style name to choose
  the built-in kit, Big Rusty or DRS Kit; the acoustic kits use stereo samples and soft/medium/hard
  velocity layers. Tuner (or G): play one string of the
  guitar into the Scarlett and tune it. Punch (or P): re-record just the highlighted part of a
  track. Your own drum sounds can be WAV, MP3 or the other files Import reads. See STUDIO.md.

RIGHT-CLICK AND THE MOUSE WHEEL
  Right-click a track's name, the tracks, or any slider for a menu (or to reset the slider).
  The mouse wheel moves whatever is under the pointer. See STUDIO.md for all of it.

CLOSING
  Close the window as usual. If the song has changes that are not saved, it asks first.

LOAD INDIVIDUAL TRACKS
  Click Load Individual Tracks (Load Tracks on narrower windows), or press Ctrl+Shift+I.
  Open the folder. Click to select one file, Shift+click for a range, Ctrl+click to toggle
  individual files, or Ctrl+A for all audio files shown. Check the selected count and click Load.
  Files start at the beginning of the song, one per empty track, in numerical filename order.
  Cancel or press Esc during loading to discard the batch. A slow file may take time to finish
  reading before the cancellation takes effect. Ctrl+Z undoes a completed batch.

  If stereo panning does not work through headphones connected directly to a Windows computer,
  open Settings > Accessibility > Audio and make sure Mono Audio is turned OFF.
