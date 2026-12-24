# 0.29.2 - USB sticks

MOKI 64 can now use the music on your USB sticks, and put what you make back on them.

## How it works
1. Plug in your USB stick. Let Linux open it (it shows up in your file manager).
2. Start MOKI 64 as usual: `bash run.sh`. Before MOKI 64 opens, the terminal says something like
   `USB: 12 song(s) from SANDISK copied to B:\USB.`
3. In Moki Studio, click **Import** (or **Open WAV to master** in the Mastering view). A list
   shows what is on the drive: click **USB**, then click a song. You can still type a path too, and
   typing the start of a name narrows the list.
4. Save your master to B: with **Mix down**, for example `B:\My Song master.wav`.
5. Quit MOKI 64. The terminal says where your files went: the folder **MOKI 64 in your home
   folder** on Linux (always), and the folder "MOKI 64" on the stick (when one is plugged in).
   Wait for your computer to finish, then unplug the stick.

## What gets carried
- **In:** music files anywhere on the stick (MP3, WAV, FLAC, OGG, M4A, AAC, AIFF, Opus, WMA)
  become WAV files in `B:\USB`, **in the same folders they are in on the stick** (since 0.29.4),
  named from the title and artist inside them when they have one (0.29.3). A song is only copied
  once. Hidden folders and the stick's own `MOKI 64` folder are left alone.
- **Out:** every file MOKI 64 made or changed on B: while it ran - anywhere on B:, `B:\USB`
  included (since 0.29.4) - goes to `~/MOKI 64` on Linux and to the `MOKI 64` folder on the stick,
  in the same folders it had on B:. If no stick is plugged in when you quit, the stick's copies wait
  and go the next time a stick is there when MOKI 64 starts or stops.
- With several sticks plugged in, music comes from all of them; files go back to the first one
  (the terminal says which).

## ffmpeg
Turning MP3, FLAC and the rest into WAV needs ffmpeg on your computer. If it isn't there, WAV
files are still copied and the terminal says how many songs were left: install it with
`sudo apt install ffmpeg` and start MOKI 64 again.

## Drive B: is bigger
The first time music comes in, B: grows from 128 MB to **15 GB** (since 0.29.5; about a day of
music as WAV), and a 4 GB B: from 0.29.2-0.29.4 grows too when it is nearly full. Copying music
always leaves **1 GB free** on B: for the songs you make, and songs at the top of the stick are
copied before the ones in folders. Everything that was on it is copied across and checked; the old disk is kept beside it as
`exchange-128MB-backup.img` (or `exchange-4096MB-backup.img`) in MOKI 64's data folder
(`~/MOKIE64-GUI-Phase1-data/`); delete it once you are happy. The 15 GB file only takes up the room
its songs use. Delete songs you are done with from `B:\USB` in MOKI 64 to
make room.

## Good to know
- The copying happens only while MOKI 64 is **not** running, so the disk is never written by two
  systems at once. A stick plugged in while MOKI 64 runs is used when you quit (files out) and the
  next time you start (music in).
- `MOKIE64_USB=off bash run.sh` turns this off. `MOKIE64_USB=/some/folder bash run.sh` uses any
  folder as if it were a stick.
- Run `python3 scripts/usb_bridge.py ~/MOKIE64-GUI-Phase1-data/exchange.img` to do the carrying
  without starting MOKI 64.
- Behind it: `tools/moki_exchange.cpp` reads and writes B: on your computer with the same FAT32 code
  MOKI 64 uses (it is built the first time, with g++), `scripts/fat32_format.py` makes the bigger
  disk, `scripts/usb_bridge.py` does the carrying, `tests/usb_bridge_test.py` tests it on a pretend
  stick. Real USB inside MOKI 64 (a USB driver) would be a much bigger job; this gets the music in now.

Back to 0.29.1: `bash rollback-to-0.29.1.sh`. Your bigger B: stays (0.29.1 reads it too).
