# MOKI64 rebuild: read this first

**What this is.** MOKI64 is Joe Drivdahl's own 64-bit operating system (not Linux). The source after 0.66.90 was lost in
December 2026; only finished builds up to 0.71.66 survive (branch `main` of this repository). This branch, `source`, starts
from the 0.66.90 source and rebuilds what is missing, then goes further.

**Rules**
- Commit and push the source to this branch after every finished piece. Never leave it only in a chat's workspace.
- Do not touch branch `main`: Joe's laptop installs updates from it (`latest.txt`). Nothing from here goes there until this
  branch does everything 0.71.66 does, and Joe says yes.
- Joe does not want to be sent anything to install before then. Explain things to him in plain words, one step at a time.
- His laptop keeps the previous kernel as a boot choice. Keep it that way.

**Test it.** `tools/bochs/` boots MOKI in the Bochs PC emulator: types, clicks, takes screenshots.
1. `git clone --depth 1 https://github.com/bochs-emu/Bochs`, apply `tools/bochs/nogui-harness.patch`, then in `bochs/`:
   `./configure --with-nogui --enable-smp --enable-cpu-level=6 --enable-x86-64 --enable-all-optimizations --enable-pci --without-x11 && make`
2. `git clone --depth 1 -b v9.x-binary https://github.com/limine-bootloader/limine`
3. `BOCHS=... LIMINE=... tools/bochs/run.sh build/current/kernel.elf DATADISK WORKDIR SECONDS "commands"` (DATADISK: a 128 MB JoeFS image,
   `release/disk-template.img` in Joe's MOKI64-0.66.83-BluetoothTone.zip, in his Google Drive).
`build.sh` needs xorriso only for the ISO; a stand-in that creates the output file is enough to get kernel.elf.

## Done
- [x] 0.72.0-dev: a slow program no longer freezes the others or gets killed after 3 seconds. The timer pauses it, the desktop
      gives it turns, keys typed meanwhile wait for it. New Console command TASKS (TASKS STOP NAME). Tested in Bochs.

- [x] 0.73.0-dev: programs run on the other cores (kernel/cores.inc: read its first lines). Tested in Bochs with 2 and 4 cores: more busy
      programs than cores, a crash on another core, TASKS STOP, decimal math in two programs at once. Not yet tried on a real laptop.

- [x] 0.74.0-dev: Moki Flight and Hearts run from their finished files (Joe's idea; apps/finished). Flown in Bochs: take-off, steering with held
      keys, the pilot's file is kept after a restart. A busy program's window keeps its last picture. Stray interrupts no longer stop a program.

- [x] 0.75.0-dev: the finished 0.71.66 Browser runs (pages, JavaScript, fetch). Memory is given to a program page by page when it first touches it
      (userland::lazy_fault), so programs may be over 256 MB. Secure pages without a helper: BearSSL, TLS 1.2 only, Mozilla's authorities (kernel/tls.inc).
      Tested in Bochs against local servers: good certificates open; wrong name, out of date and unknown authority are refused.
      NOT yet tried: a real web site over the internet; TLS 1.3 (sites that refuse 1.2 will not open); the second Browser window (call 106).

- [x] 0.76.0-dev: Files (several items, clipboard, two kinds of delete, undelete list) and Console (mark, copy, paste), written new. Tested in Bochs
      on C: only: B: (USB stick) and Z: (network folder) go through the same code but were not tried.

- [x] 0.77.0-dev: push-in buttons for every program (call 18) and a person's own song folder (call 83 with 1). With these our Studio source does
      what the finished 0.71.66 Studio does (compared call by call). Tested in Bochs; no sound card there, so playing and recording were not tried.

- [x] 0.78.0-dev: Flight's engine sound (include/synth.hpp, worked out from the 0.71.66 kernel; kernel/hda.inc plays it, game_sound() in game.inc
      starts and stops it) and UPDATE straight from GitHub, UPDATE ALL. Tested: the sound maker on the host; the updater in Bochs against a
      pretend update page (damaged file refused; program installed, old copy kept, restarted). NOT tried: the sound on a real sound chip,
      UPDATE ALL replacing a kernel on a real drive (Bochs has neither), the real GitHub from MOKI.

- [x] 0.79.0-dev: the second Browser window (part 16 of memory; made from the built-in Browser with apps/finished/BROWSER2.DIF, or
      C:\APPS\BROWSER2.APP; kernel/wbp.inc) and the Wi-Fi watchdog (include/wifiwatch.hpp, aic_watchdog in kernel/aicnet.inc). Tested in Bochs:
      two windows, each its own secure page. The watchdog's rules are tested on the host; the rejoining itself needs Joe's Wi-Fi card.

- [x] 0.80.0-dev: TLS 1.3 (include/tls13.hpp, new; it uses BearSSL's cryptography; kernel/tls.inc picks 1.2 or 1.3), HTTPS, NETTIME. 0.71.66
      had TLS 1.3 only. `./test-tls13.sh` runs it against OpenSSL: every cipher, curve and kind of certificate, key updates, bad certificates,
      1200 damaged connections with FLIPS=1200. In Bochs: sites that accept only 1.3. NOT yet tried: real web sites from MOKI.

- [x] 0.81.0-dev: SSH (include/ssh2.hpp, include/ed25519.hpp, kernel/ssh.inc), DELL, BACKUP, LAG, JS. `./test-ssh2.sh` runs the client against
      OpenSSH's own server (commands, a shell, 5 MB, new keys in the middle, wrong passwords, damaged connections, nonsense). In Bochs: first
      login with its question, a command, a shell, a changed key refused, BACKUP compared file by file, a script. NOT tried: the real Dell.

- [x] 0.82.0-dev: memory above 1 GiB for programs (HighPages in include/pages.hpp). Tested in Bochs with 1 and 2 GB.

- [x] 0.83.0-dev: moving from 0.71.66 (image_mark in kernel/userland.inc, list_mark in include/permissions.hpp, tests/espupdate.cpp). Practice
      run in Bochs with the real 0.71.66 kernel: it downloaded and checked this kernel in 5 pieces; this one then ran on the same drive C with
      every program opened, files, deleted files, settings and the Flight pilot kept; 0.71.66 ran again on that drive afterwards. The swap on
      the boot partition was tested with the power cut at 400 places (host). NOT tested: Joe's real drive, Wi-Fi, touchpad and sound with this kernel.

- [x] 2026-12-24: 0.83.0 put on the update page (branch `main`) after Joe said yes. Built from this branch with VERSION 0.83.0. To take it back: put the 0.71.66 latest.txt (commit 80ec82b36963) back on `main`.

- [x] 0.83.2-dev: 0.83.0 looped on the laptop (AMD): see CHANGELOG. latest.txt on `main` went back to 0.71.66 the same day. Reproduced in Bochs made
      strict like AMD (WRMSR that changes EFER.LMA gives #GP; cpu model=ryzen, built with --enable-avx --enable-evex --enable-svm); fixed there.
      TEST EVERY RELEASE THAT WAY. The laptop now has kernel.elf = 0.83.0 (bad), kernel.old = 0.71.66 (good), and the installer in 0.71.66 copies kernel.elf over
      kernel.old. So FIRST put 0.71.66 on again as 0.71.67 (same file, only the number changed), and only then a new version.

- [x] 2026-12-24: the laptop took 0.71.67 (works; Wi-Fi missed one start, came up on the next). Then 0.83.2 put on `main` after Joe said yes. If it fails: put the 0.71.67 latest.txt (commit 34f3eda) back.

- [x] 0.83.2 runs on Joe's laptop (2026-12-24): 4 cores, Wi-Fi, Browser. CORES TEST there: 1.7 times with the short job; 0.71.66 said 2.2 with its longer job, which 0.84.0 has again.
- [x] 0.84.0: thumb drives (kernel/usbdisk.inc sectors and plugging, kernel/drives.inc drive B:, drive_tick in kernel/desktop.inc), EJECT. Tested in
      Bochs with tools/bochs/run-usb.sh and the patches in tools/bochs/patches (GPT, MBR, no table, exFAT refused; copying both ways; pulled out while copying).
      NOT tried: a real thumb drive, a USB hub (not supported), exFAT (to do: most drives of 64 GB and up come that way).

- [x] 2026-12-24: 0.84.0 put on `main` after Joe said yes. If it fails: put the 0.83.2 latest.txt back (the commit before it on `main`).

- [x] 0.84.0 runs on Joe's laptop; a real 16 GB thumb drive (FAT32 after formatting in Linux Mint) works. 0.84.1: Eject by right-click (eject_drive in kernel/file_manager.inc).
- [x] 0.84.1 on the laptop: Eject by right-click works, Flight's engine sounds, CORES TEST 1.9.
- [x] 0.84.2: Player plays from B: (src_read_b in kernel/hda.inc, tests/song_b.cpp). NOT tried: hearing it (Bochs has no sound chip).
- [x] 0.84.2: formatting thumb drives (include/fat32_format.hpp, tests/fat32_format.cpp: 50 MB to 500 GB; format_* in kernel/drives.inc and kernel/file_manager.inc). NOT tried on a real drive.
- [x] 0.84.2: discs as drive D: (include/disc.hpp: ISO 9660, Joliet, Rock Ridge, music tracks as .wav; kernel/optical.inc: AHCI and IDE, coming and going, Console; hooks(path) in
- [x] 0.85.0: burning CDs (include/burn.hpp: songs, ISO 9660 + Joliet, the steps of a burn; kernel/burner.inc; packet_out in kernel/optical.inc, SATA only; burn_* in kernel/file_manager.inc; tests/burn.cpp, pretend_burner.hpp, iso_judge.py). Joe burned a music CD of six songs with it on his laptop on December 24 (5 to 6 minutes). DVDs are refused.
- [x] 0.86.0: MP3 songs (include/mp3.hpp; include/mp3_core.hpp made by tools/make_mp3_core.py; an open MP3 looks like a .wav in hdax::src_open, raw_open gives the file itself; tests/mp3.cpp compares with ffmpeg: never more than 1 of 32768 off). NOT tried: hearing one (Bochs has no sound chip). Burn times in burn::Job::count: "waited 0 times" means the drive was never full, so MOKI was the slow one.
- [x] 0.87.0: making MP3s (include/mp3_make.hpp: own work, long blocks only, a simple hearing model with scale factors, bit reservoir; kernel/mp3maker.inc; mp3_ask and friends in kernel/file_manager.inc; tests/mp3_make.cpp). Weak spot: a sudden sound out of silence gets a little noise before it (no short blocks). NOT tried: a real music CD as the source.
- [x] 0.88.0: mastering several songs (include/song_master.hpp with the chain of apps/studio/master.hpp, which now also runs at 44100; kernel/masterer.inc; master_ask and friends in kernel/file_manager.inc; tests/song_master.cpp compares with Studio itself: at most 2 of 32768 off). NOT tried: on the laptop.
      kernel/zhooks.inc sends D: and Z: each to their own calls). Tested: tests/disc.cpp, tests/optical.cpp (strict pretend SATA port), Bochs with a disc on IDE (CD=file in run-usb.sh).
      NOT tried: Joe's real drive (SATA port 1), a real music CD, a pressed DVD. Not supported: discs that only have UDF. Movies: would need a video player; no breaking of copy protection.
- [x] 0.89.0: copying in the background (kernel/copier.inc: read its first lines; it replaced fm_transfer and fm_paste's loop), rename and server-side copy in include/smb.hpp (SET_INFO, FSCTL_SRV_COPYCHUNK), 16/24/32 bits in include/song_master.hpp (burn::Song::fine gives 24 bits). Tested: tests/smb_test.py, tests/song_master.cpp (beside Studio's Mix down), and in Bochs (AMD-strict) with tests/smb_server.py as the Dell and a USB stick: every pair of drives compared byte by byte, Cancel, disk full, connection cut, a server without copy support. tools/bochs/run-usb.sh wants XP=', port1=disk, options1="speed:super, path:FILE"'. NOT tried: a real Samba, the laptop.
      A build from this branch with VERSION 0.88.1 gives the published 0.88.1 but for file paths, so the published kernels have no Wi-Fi/Bluetooth firmware for the built-in Realtek card (the USB card does not need it).
- [x] Moki Navigator 1.0 for Windows (windows/navigator, build-navigator.sh; one file, no C++ library). Copying is Windows' CopyFileEx, mastering and MP3s are our own code. Tested in Wine built from source (clang 18 as the Windows compiler with mingw-w64's headers; CopyFileEx's progress had to be added to Wine): a song mastered there is byte for byte the one MOKI64 made. NOT tried: a real Windows, a network drive. Left out: burning CDs.
- [x] Moki Navigator 1.1: burning CDs (windows/navigator/burn_windows.inc). include/burn.hpp does it, through SCSI pass-through; when Windows keeps the drive for administrators, a second copy (runas, /opendisc) opens it and hands the handle over. Tested in Wine with a patched DeviceIoControl in front of tests/pretend_burner.hpp: music CD, file disc (iso_judge.py), practice, CD-RW, no disc, DVD, used disc, write failure, too long. NOT tried: a real burner, a real Windows permission question.
- [x] Moki Navigator 1.2.1: Eject, names the program that has the drive open (who_has), Try again and Eject anyway (windows/navigator/eject_windows.inc): CM_Request_Device_Eject on what the disk hangs on, or lock, dismount and eject for one card of a reader. Tested in Wine with pretend devices (cfgmgr32 and DeviceIoControl patched). NOT tried: a real stick in a real Windows. MOKI64 itself has Eject since 0.84.1 (right-click on B:). Joe: ejecting on his real Windows 1.2 was refused, and so was Windows itself until Continue.
- [x] burn::Song changes the sample rate with a 64-point Kaiser sinc (table made by the compiler, whole numbers only at run time); before, four points, which dulled the treble of 48 kHz songs on music CDs (-2 dB at 16 kHz) and folded noise back. Published with 0.89.1.
- [x] 0.90.0: the big file list (include/joefs64.hpp: read the notes at `capacity`, `more_files` and `fewer_files`; GROW FILES in kernel/storage_shell.inc). Superblock version 2; the two snapshots (408 blocks each)
      sit in the data area; the small ones at 2 to 33 stay reserved and untouched. The drive is only changed when Joe types GROW FILES, so updating to 0.90.0 still leaves 0.89.1 usable as the previous version.
      BEFORE he types it, kernel.old must be 0.90.0 or newer too, or the previous version in the boot menu has no drive C (it refuses the drive and writes nothing). So: publish 0.90.0, later one more version, and only then GROW FILES.
      Tested: tests/joefs_big.cpp beside the file system of 0.89.1 (tests/fixtures/0.89.1), power cut at the steps of the change, the way back and ordinary changes; in Bochs (AMD-strict): the change, 400 files in one folder, Files,
      Undelete, plug pulled, 0.89.1 refusing the drive. NOT tried: a real SATA drive, the laptop.
- [x] 2026-12-25: 0.90.0 put on `main` after Joe said yes. If it fails: put the 0.89.1 latest.txt (commit aa3e782) back. GROW FILES waits until the previous version on his laptop is 0.90.0 or newer.
- [x] 0.91.0: recording through HDA (include/hdamic.hpp finds and opens the way from a microphone to a converter; the end of kernel/hda.inc: the stream and HDA MIC; HdaShim in apps/studio/platform.inc makes it look
      like the AC'97 input Studio knows). Joe's chip is a Realtek ALC257 (10EC:0257) behind 1022:15E3: built-in microphone 18 -> 36 -> converter 7, jack 25 -> 35 -> converter 8. Tested in QEMU 9.2 with tools/qemu/moki-alc257.c, a pretend
      ALC257 (copy it to hw/audio, add it to meson.build, -device intel-hda -device moki-alc257): both microphones, takes and an overdub correct to the last sample, Flight's engine beside Studio. NOT tried: the laptop.
      If the jack is silent there: a headset (4 rings) may need Realtek's own switch for it, which is not done. If only silence comes in: Joe's photo of HDA MIC says which step.
- [x] 2026-12-25: 0.91.0 put on `main` after Joe said yes. If it fails: put the 0.90.0 latest.txt (commit 5c0370f) back.
- [x] 2026-12-25: 0.91.0 runs on Joe's laptop (previous version there: 0.90.0). HDA MIC hears the built-in microphone, and he used GROW FILES: his drive C has the BIG file list now.
      So NEVER put 0.89.1 or older back on `main`: it cannot open his drive. 0.90.0 (commit 5c0370f) is the oldest that can. Not heard yet: a recording in Studio, the jack.
- [x] 0.92.0: battery gauge and screen brightness (include/battery.hpp, kernel/battery.inc, kernel/gauge.inc). From Joe's tools/laptop-look.sh report of 2026-12-26 (Lenovo 81LX, IdeaPad L340-15API, BIOS ARCN37WW):
      the battery's numbers are plain memory at FF000400 (ERAX in the DSDT; the names B1RC, B1FC... are looked up there), the brightness is BL_PWM_CNTL (17520 in BAR5 of 1002:15D8), as in Linux' dce_panel_cntl.c.
      Tested in Bochs (AMD-strict) with tools/bochs/pretend_laptop.inc (put it into iodev/ and apply laptop.patch; MOKI_LAPTOP=folder). NOT tried: the laptop. Not sure there: the brightness keys. MOKI does not switch
      the laptop to ACPI mode, so the firmware may keep the keys to itself; the line FOR CLAUDE of BATTERY says (KEYS counts what the helper chip told us, ACPI 0 or 1).
- [x] 2026-12-26: 0.92.0 put on `main` after Joe said yes. If it fails: put the 0.91.0 latest.txt (commit 9313c6b) back.
- [x] 2026-12-26: 0.93.0 put on `main` after Joe said yes (commit cf5c0b9). If it fails: put the 0.92.0 latest.txt (commit 62304f4) back.
- [x] 2026-12-26: 0.94.0 put on `main` after Joe said yes (commit bc7555f). If it fails: put the 0.93.0 latest.txt (commit cf5c0b9) back.
- [x] 2026-12-26: 0.95.0 put on `main` after Joe said yes (commit f51660f; six pieces now, the updater takes eight and 24 MB). If it fails: put the 0.94.0 latest.txt (commit bc7555f) back.
- [x] 2026-12-27: 0.99.1 put on `main` after Joe said yes (commit b3c1c21). If it fails: put the 0.99.0 latest.txt (commit f1f24ee) back.
- [x] 0.99.1: reconnecting. include/wifiwatch.hpp (new rules, tests/wifiwatch.cpp), smb_keep_tick in kernel/smb_shell.inc (Z:), rw_broke and state Again in kernel/remote.inc, ssh2::Client::ping, net_keep_tick. 0.99.0 runs on Joe's laptop with his real Dell ("working pretty good, as long as the network stays up").
      Tested in Bochs: line cut, Dell off and on, line silent, browser closed on purpose. NOT tried: a real Wi-Fi drop (no Wi-Fi card in Bochs). Joining still stops the desktop for as long as it takes; next step would be to do it in pieces.
- [x] 2026-12-27: 0.99.0 put on `main` after Joe said yes (commit f1f24ee). If it fails: put the 0.98.0 latest.txt (commit ed5e623) back.
- [x] 0.99.0: the Dell Browser. kernel/remote.inc (window, SSH of its own), include/rfb.hpp (RFB client: Tight, JPEG, inflate), tools/dell/moki_web.py (built into the kernel, sent over SSH, runs on the Dell: Xvfb, a small window manager, the browser, x11vnc). Wanted by Joe because MOKI felt cut off without a real browser and mail. Next: a mail program; then sound, downloads to MOKI.
      Test: tests/rfb.cpp (live through tests/rfb_test.py, or "damage" with a recorded session). Tried in Bochs against an OpenSSH server, x11vnc from its GitHub source and Chrome 159. NOT tried: the real Dell, Firefox, the mouse wheel in MOKI, the laptop.
- [x] 2026-12-26: 0.98.0 put on `main` after Joe said yes (commit ed5e623). If it fails: put the 0.97.1 latest.txt (commit 14b6dca) back.
- [x] 0.98.0: words in the Browser's address box are searched for. include/websearch.hpp decides (tests/websearch.cpp); wbp_heard in kernel/wbp.inc changes the address inside the finished Browser when it logs "BROWSER: go ". Tested in Bochs against a stand-in page, not against the real frogfind.com. A whole new Browser (NetSurf, plain C) was talked about; Joe wants to think about it.
- [x] 2026-12-26: 0.97.1 put on `main` after Joe said yes (commit 14b6dca). If it fails: put the 0.97.0 latest.txt (commit aa0c246) back.
- [x] 0.97.1: new words in the dedication box (logo_desktop_press in kernel/desktop.inc).
- [x] 2026-12-26: 0.97.0 put on `main` after Joe said yes (commit aa0c246). If it fails: put the 0.96.0 latest.txt (commit 7553135) back.
- [x] 0.97.0: the icon view of Files. kernel/fileicons.inc (pictures, names, VIEWS.TXT in the person's folder), calls 115 fm_view and 116 fm_icon, apps/user/files_app.cpp (per_line, line_h, item_at), pictures from tools/make_file_icons.py. fmp_load takes the built-in Files when the copy in C:\\APPS has no "FILES VIEW 1" in it (a copy from before). Test: tests/files_app_host.cpp.
- [x] 2026-12-26: 0.96.0 put on `main` after Joe said yes (commit 7553135). 0.95.0 runs on Joe's laptop, Moki Code too. If it fails: put the 0.95.0 latest.txt (commit f51660f) back.
- [x] 0.96.0: FAT16 and FAT12 in include/fat32.hpp (Fs::bits; the fixed top folder has cluster numbers of its own from fixed_root on). `./test-fat.sh`, and tests/espupdate.cpp again because the updater
      uses the same code. In Bochs: a drive laid out like a Zip disk (part 4 of the table). NOT tried: a real FAT16 drive, a real Zip drive (changing disks in it was not looked at: the drive itself stays plugged in).
- [x] 0.95.0: Moki Code (toolkit/code/README.md): TinyCC (commit 99bb05f00fa6494edb695c2e4df8140ef85e9c0a of github.com/TinyCC/tinycc) and an editor as one toolkit program in part 18.
      kernel/myprog.inc now has two of everything (k 0: the person's program, 1: Moki Code). Tests: ./test-code.sh. Checked in Bochs: writing, running, a mistake, a crash with its line, a program that never ends,
      the examples, opening from Files. NOT tried: a regular (not admin) person; the laptop.
- [x] 0.94.0: exFAT (include/exfat.hpp, new, written from Microsoft's published description; include/bdrive.hpp joins it with fat32.hpp, and the kernel's `exchange` is a BDrive).
      Entry::cluster and size are 64 bits now. Tests: `./test-exfat.sh`; tests/song_b.cpp plays from one. To have other programs judge: clone github.com/exfatprogs/exfatprogs and
      github.com/relan/exfat, build fsck.exfat (gcc lib/*.c fsck/*.c with a small config.h that sets PACKAGE_VERSION) and rx (tests/exfat_other.c with relan's libexfat/*.c), then REFEREE=that-folder ./test-exfat.sh.
      Checked that way: long random runs on clusters of 512 bytes to 1 MB, drives that both programs wrote to in turn, a 5 GB file, 453 power cuts, 1300 damaged drives (no crash, no hang), and in Bochs a 60 GB drive.
      NOT tried: a real exFAT drive on the laptop, one set up by Windows or a camera; drives with 4096-byte sectors are refused; no FORMAT as exFAT.
- [x] 0.92.1: a disc that is in the drive when MOKI starts opens nothing (optical::settled). Joe saw the Player open at every start with a music CD in. Tested in Bochs with a data disc: in at the start, used, out, in again. A music CD takes the same way but was not tried. In `source` only, NOT on `main` until Joe says yes.
- [x] 2026-12-27: 0.100.0 put on `main` after Joe said yes (commit 7d5d075). If it fails: put the 0.99.1 latest.txt (commit b3c1c21) back.
- [x] 0.100.0: the Player's equalizer (include/player_eq.hpp: read its first lines; EQ in kernel/hda.inc, calls 117 and 118 in kernel/plp.inc, eq_* in apps/user/player_app.cpp, settings in PLAYEREQ.TXT in the person's folder).
      Listening only, by Joe's choice: his masters (made on Beyerdynamic headphones) stay as they are; it is there to tame his two bassy Beats Pills. plp_load takes the built-in Player when the copy in C:\\APPS has no "PLAYER EQ 1" in it.
      A program now gets a drag (6) and a release (7) in the Player window. userland::text_from_user: a path is read only up to its end (progfs_path read 512 bytes, past the top of a program's stack: a kernel panic).
      Tests: tests/player_eq.cpp, tests/player_app_host.cpp. In QEMU with moki-alc257.c what reached the DAC was measured: Beats Pill -3.7 dB at 80 Hz, a slider dragged during a song, flat and off exact.
      QEMU 9.2 builds without gitlab.com: subprojects keycodemapdb and dtc from github.com/qemu and github.com/dgibson, tests/fp left out. NOT tried: the laptop, real speakers.
- [x] 2026-12-28: 0.101.0 put on `main` after Joe said yes (commit 645bf96). If it fails: put the 0.100.0 latest.txt (commit 7d5d075) back.
- [x] 0.101.0: the Task Manager (kernel/taskman.inc: read its first lines; include/taskview.hpp has the sums, tests/taskview.cpp).
      The kernel draws it, so that it opens when a program hangs. Measured with the processor's own clock: Proc::fine and Core::fine (all of a program's time), userland::first_core (programs on the first core), tm_round (the first core
      never sleeps, so a round of the desktop in which nothing was done is not counted). A new part of the kernel gets its own line with a TmPart around it and a name in tmk_names. tm_end knows how to close each program: a new program slot needs a case there, and a name in tm_name.
      userland::before_release: stp_silence stops the sound chip before Studio's pages are given back (tests/studio_silence.cpp, in a pretend AC'97 card).
      Tested in Bochs with 1 and 4 cores: programs in the list, a program on another core, a hung program ended with keys, Calculator with the mouse, Files, Browser, Player and Studio ended, Files and Studio opened again. NOT tried: the laptop, ending Studio while a real sound chip plays, Wi-Fi and the Dell Browser in the list.
      Joe does not want a mail program: he reads his mail in the Dell Browser (2026-12-28). Next idea: services (a program without a window that may use the network and is started again when it crashes), and then the Dell Browser out of the kernel.
      The published file was also booted AMD-strict (2 and 4 cores): Bochs with --enable-avx --enable-evex --enable-svm and tools/bochs/patches/amd-efer.patch, and `cpu: model=ryzen, ...` in run.sh. Without those three options Bochs does not know model=ryzen.
- [x] 2026-12-28: 0.102.0 put on `main` after Joe said yes (commit 2e2e783). If it fails: put the 0.101.0 latest.txt (commit 645bf96) back.
- [x] 0.102.0: rw_show in kernel/remote.inc draws only what is new of the Dell Browser's picture (rfb::Client::hurt says where) and puts back the shadows and round corners of the windows in front (tu_shadow and tu_frame_color in kernel/tuey.inc: change a frame there and both follow).
      include/rxline.hpp and aic_rx_ready: 48 buffers of 4 KB for the Wi-Fi card.
      Joe's laptop (2026-12-28, 0.101.0): Task Manager works, 4 cores, 13.9 GB; a YouTube video in the Dell Browser takes 36% of core 1 and stops now and then for about a second, with core 1 idle meanwhile; ping to the Dell 1 to 13 ms, none lost. Whether the Wi-Fi buffers or the Dell are the cause is NOT known.
      Tested: tests/rxline.cpp, wifi_card in tests/usb.cpp (a pretend card that sends while nobody listens), tests/rfb_hurt.cpp, and in Bochs a made-up picture under three windows, every partial drawing compared with a full one, pixel by pixel. NOT tried: the real card, a real Dell.
- [x] 2026-12-29: 0.109.0 put on `main` after Joe said yes (commit 6125913). If it fails: put the 0.108.2 latest.txt (commit 76d218f) back. The nightly backup. The published file was booted AMD-strict with 4 and 2 cores, with a backup on it. include/nightly.hpp (when it is due, the settings file, the copying as small steps), kernel/nightly.inc (nb_tick, NIGHTLY), smb::Client::set_written, smbk::leave_keys and smbk::drops.
      Tested: tests/nightly_test.py (build/nightly from tests/nightly.cpp) with a real JoeFS disk: a Dell that keeps no dates, one that wants signing, a full one, and 570 broken connections; nothing that was backed up was ever lost. In Bochs with tests/smb_server.py: first backup, a night missed because the computer was off, changed and deleted files, typing meanwhile, the Dell switched off in the middle and on again; every file compared.
      NOT tried: the laptop, a real Samba (does it keep the date set by set_written? if not, contents are compared instead: slower, still right), Wi-Fi, drive C with many gigabytes.
      T0=... in tools/bochs/run.sh sets the clock of the pretend computer.
      The first backup on the laptop worked (136 files), and the second copied none: the real Dell keeps the dates.
- [x] 0.115.0: a map of the memory (top page table) for each program, wanted by Joe on 2027-01-02. In `source` only, NOT on `main` until Joe says yes. kernel/userland.inc (read the lines at `root`: fresh_map, enter_map, take_page_for, syscall), cores.inc (Core::map),
      page_fault in main.cpp, the ways back to a program in start.S and user.S. MOKI's own map (kernel_root) still has all programs; a call is answered on the program's map and page_fault changes to MOKI's when something is not in it. map_mmio always works in MOKI's map.
      Tested in Bochs AMD-strict with 4, 2 and 1 cores: APP TEST 0 to 8, APP BG PEEK and POKE (the same mistakes on another core; on 0.114.0 tests 5 and 6 get through and 7 and 8 halt the computer), every program opened and used beside the others, a page over the network in the Browser,
      a program made and run in Moki Code, Flight. As fast as before there. NOT tried: the laptop; so Wi-Fi, sound, Studio with sound and the Dell Browser with this kernel. Bochs: IPS=250000000 and "slow 700" before typing, or letters get lost (0.114.0 loses them too).
- [x] 2027-01-02: 0.114.0 put on `main` after Joe said yes (commit d2b1802). If it fails: put the 0.113.0 latest.txt (commit 3cd8de5) back. The published file is the one that was booted AMD-strict with 4 and 2 cores.
- [x] 0.114.0: Bowling, wanted by Joe on 2027-01-02 ("a challenge"). include/bowling.hpp (score sheet, pins and ball, Earl's and Rosie's play: they try 36 throws in their heads, then the arm is off by a bit: `arm`),
      apps/user/bowling_app.cpp (draws the alley itself into `buf`, whole numbers only, one SYS_BLIT; 3 ms a picture on the host at 820x680, 10 ms at 1900x1000), kernel/game.inc (bowling_launch; score file BOWLING.TXT, format 1). The sound ring is a quarter of a second
      behind, so hear() works the throw out beforehand on a copy of the lane and asks for each bang 250 ms early (AHEAD): Lane::step must stay the same for the same seed. Tested: tests/bowling.cpp (200000 sheets counted two ways, strikes by where the ball hits, averages:
      Earl about 135, Rosie about 148), tests/bowling_app_host.cpp (27 whole games in nine window sizes, 108 times closed and opened, spoiled files; 9 of them with the memory checker), Bochs AMD-strict with 4 and 2 cores: Start menu, a throw, computer off in the middle of a frame and
      back. NOT tried: the laptop, and so the sound (Bochs has no sound chip) and how smooth it is on the big screen. Tools for Bochs: a blank drive C can be made on the host with jfs::Fs::format_blank, no need for Joe's disk template.
- [x] 2027-01-01: 0.113.0 put on `main` after Joe said yes (commit 3cd8de5). If it fails: put the 0.112.0 latest.txt (commit 190cd2a) back. The published file is the one that was booted AMD-strict with 4 and 2 cores
- [x] 0.113.0: Blackjack keeps the table in the middle of a hand, and Cash out; wanted by Joe on 2027-01-01. bj::Record in include/blackjack.hpp: the shoe comes from one number (Game::deck), a hand is played again from your
      decisions (Game::resume), so BLACKJACK.TXT stays under the kernel's 256 letters (format 2; 0.112.0's file is still read, but 0.112.0 does not know format 2 and starts with $1,000). Change how Earl, Rosie or the dealer decide, or the order of the cards, and a hand kept by an
      older version comes back different: then raise the format number. game_launch_program has `want`: the words "BLACKJACK 2" must be in C:\\GAMES\\BLACKJACK.APP, else the built-in game runs. Tested: tests/blackjack_app_host.cpp (4791 times left in the middle and came back,
      20000 spoiled files, cash out in seven window sizes), tests/blackjack.cpp, Bochs AMD-strict with 4 and 2 cores: saved in a hand, computer off, the same cards after the restart, cashed out with the mouse. NOT tried: the laptop.
- [x] 2027-01-01: 0.112.0 put on `main` after Joe said yes (commit 190cd2a). If it fails: put the 0.111.0 latest.txt (commit 329e89d) back. The published file was booted AMD-strict with 4 and 2 cores.
- [x] 0.112.0: Blackjack, wanted by Joe on 2026-12-31, with two other players (his choice). include/blackjack.hpp (rules, the other two's play), apps/user/blackjack_app.cpp, apps/user/cards.hpp (taken out of solitaire_app.cpp;
      Solitaire's pictures are the same to the pixel), kernel/game.inc (blackjack_launch; calls 120/121: a game's own score file, the kernel chooses the name; GameState::calm: a tick only repaints when the program returns 1). Programs here have NO constructors run: a global
      with first values must be `constinit`. Tested: tests/blackjack.cpp (12 million rounds by the book: the house keeps 0.39 percent, as known for these rules), tests/blackjack_app_host.cpp (1400 rounds clicked in seven window sizes), Bochs AMD-strict with 4 cores (played,
      closed, reopened with the money kept, full screen, Solitaire afterwards). tests/login_gui.cpp does not compile since before 0.111.0 (wc_reset). Not in it: insurance, surrender, sounds.
- [x] 2026-12-31: 0.111.0 put on `main` after Joe said yes (commit 329e89d). If it fails: put the 0.110.1 latest.txt (commit 3658332) back. The published file was booted AMD-strict with 4 and 2 cores.
- [x] 0.111.0: titles on music CDs (CD-Text), wanted by Joe on 2026-12-31. include/cdtext.hpp (the packs), include/burn.hpp (states Ready, Plan, Lead: session at once with a cue sheet; without titles
      it burns track at once as before), kernel/burn_names.inc (the box; CDTITLES.TXT in the person's folder keeps the last CD typed). Job::way 0 to 3: which block type and lead-in time the drive took; "titles way N" stands in the result.
      Tested: tests/burn.cpp (22 kinds of drives and 8 failures), tests/optical.cpp (over the pretend SATA wire), 378 discs' titles read by GNU libcdio (tests/cdtext_judge.c), the first packs equal to libcdio's sample byte for byte. In Bochs with a pretend drive
      put into kernel/burner.inc: typing, scrolling, Titles, No titles, a burn, the titles back after a restart. The real kernel starts in Bochs with 4 cores. NOT tried: a real drive (the next thing: Practice, then one disc), 
      building Moki Navigator for Windows, which shares burn.hpp (no mingw here); it does not ask for titles. Not in it: ISRC and UPC codes, showing the titles of a disc in D:.
- [x] 2026-12-29: 0.110.1 put on `main` after Joe said yes (commit 3658332). If it fails: put the 0.110.0 latest.txt (commit 28bf03c) back. Studio's sound: heap_pages in kernel/userland.inc from 65536 to 786432, at 4 GiB above the start of its part (heap_off, heap_end); pages for the sound chip (call 49) now always come from below 1 GiB; call 48 tells what is really left. Seen on Joe's laptop: "Load failed for BartendersBlues_TRK23.WAV. Out of memory for audio."
      Tested in Bochs AMD-strict with 3 GB: 2.7 GB taken, every page checked, half given back and taken again, all returned; tracks loaded from Z: across the old limit. NOT tried: a sound card (Bochs has none here), the real song.
      Known, not changed (Joe said no for now): while a job of Studio runs in the background, PE_TICK in apps/user/studio_app.cpp sets dirty every time, so the whole screen is painted all the time: about 3/4 of core 1. Painting only when the message changed would make loading from Z: faster.
      Joe's laptop, 0.110.0: IMAGE NOW (486 MB, 151 files) and starting from the rescue thumb drive work, with Wi-Fi, the saved Dell login and the list of images. Putting an image back was not tried there.
- [x] 2026-12-29: 0.110.0 put on `main` after Joe said yes (commit 28bf03c). If it fails: put the 0.109.0 latest.txt (commit 6125913) back. Images of drive C. include/diskimg.hpp (the file, making it, putting it back), kernel/imager.inc (IMAGE NOW, IMAGE STICK), kernel/rescue.inc (kernel command line "rescue": shell() goes there before anything touches drive C), Fs::frozen.
      Tested: tests/diskimg_test.py (build/diskimg from tests/diskimg.cpp): broken lines, full Dell, damaged and lying images, power cut at many places. tests/ahci.cpp works again (window = whole partition, several pages per command) and puts pieces back on the simulated SATA drive. In Bochs AMD-strict, 4 cores: stick made and read by a separate program, started with the menu file from the stick (BIOS Limine), NO changes nothing, power cut at 30 %, done again, all blocks compared.
      NOT tried: the laptop's UEFI starting from the stick, Wi-Fi in rescue, a real thumb drive, drive C of many gigabytes. If the power goes half-way the saved Wi-Fi and Dell logins are gone from drive C, so the person types them.
      Between images (Joe asked, 2026-12-29): include/catchup.hpp brings the files of BACKUP\NIGHTLY\LATEST that are younger than the image back, from kernel/rescue.inc. nb::Config.hold (HOLD= in NIGHTLY.TXT, the image's date) keeps the nightly backup still until that is done or NIGHTLY RESUME; LAST.TXT on the Dell says when the last whole backup began.
      Tested: tests/catchup_test.py (build/catchup from tests/catchup.cpp): power cut at 150 random places, broken lines, planted account files, a full drive, random histories; and in Bochs the whole story, with NO first and YES later.
      The boot partition is not in the image: a new drive needs install-to-laptop.sh first.
- [x] 2026-12-28: 0.108.2 put on `main` after Joe said yes (commit 76d218f). If it fails: put the 0.108.1 latest.txt (commit ba99129) back. include/stuck.hpp: input without a picture for 3 s: order Refresh (a whole picture), 8 s later rw_broke if SSH still talks. Say::asked and got.
      Why: on Joe's laptop (0.108.1) the Dell Browser stood still for some minutes (19:31 to 19:35) and came back by itself; other windows worked, the Dell's load was 0.54. Cause NOT known. The lines in LAG say next time: forgotten question, sharing stuck, or the same picture (Firefox).
      Tested in Bochs: x11vnc stopped with SIGSTOP (connected again), a program that leaves out a question (repaired). A key pressed while the sharing is stuck is lost.
- [x] 2026-12-28: 0.108.1 put on `main` after Joe said yes (commit ba99129). If it fails: put the 0.108.0 latest.txt (commit 03850ea) back. kernel/cores.inc: Core::began and to are both taken by the core itself (never subtract one core's rdtsc from another's: on Joe's laptop they differ). Shown in Bochs with IA32_TSC of the other cores set 20 s ahead.
      include/rfb.hpp Link::take: a delivery that ends right after a piece's head was "damaged" (tests/rfb_link.cpp). tests/dell_app_host.cpp runs the Dell Browser's program at full speed against a real sshd: 240 s, 348 MB, 20 pictures/s, 23% of a core. Joe's laptop runs 0.108.0 (it connects; quiet page: spikes to 100%, which were this).
- [x] 2026-12-28: 0.108.0 put on `main` after Joe said yes (commit 03850ea). If it fails: put the 0.107.0 latest.txt (commit d0fe849) back. The Dell Browser out of the kernel: apps/user/dell_app.cpp (slot 18, SSH + RFB + JPEG, its own BearSSL in build/bearssl-app), include/dellink.hpp (call 119, permission DellLink), rw_swap/rw_load/rw_tick in kernel/remote.inc.
      New for every program: a worker can sleep in a call (Proc::nap and asleep, result 6 of user_resume), userland::there() checks that memory really is there before the kernel touches it. Older calls still check only the range (in_program).
      Joe's laptop with 0.107.0: "did not confirm" 0 (was 8), 9 other waits in 3308 pictures, 2 of them the Dell's Wi-Fi. He says "it's not too bad". The Dell's card has no 5 GHz.
      Tested in Bochs (AMD-strict, with --enable-e1000 and slirp) against OpenSSH from GitHub, x11vnc and Chrome 159: first key, login, wrong password, typing, mouse, maximize, End Task, 1, 2 and 4 cores, a program that crashes (ud2), one that gives wrong addresses. 32 pictures in 64 s, 0.107.0 11 in 49 s.
      Also a line cut (back by itself) and a paste from MOKI into the page. NOT tried: the laptop, the real Dell, copying from the page into MOKI. Still to do: SSH in the Console stops the desktop's round (and with it the Dell Browser).
- [x] 2026-12-28: 0.107.0 put on `main` after Joe said yes (commit d0fe849). If it fails: put the 0.106.0 latest.txt (commit 51c5396) back. include/nudge.hpp: everything unconfirmed again at once (tcp_rexmit_rto_prepare/commit, nrtx kept), 30 to 60 ms, afresh after every confirmation.
      Joe's laptop with 0.106.0 (182 s): 2365 pictures, asked again 48 times, 8 waits over 300 ms, all "did not confirm", BOTH answered in all 8 (10 of 10 calls in the longest, 615 ms; confirmed at 225 to 539 ms). So the air is fine and the slow repair was ours.
      tests/net_loss.cpp shows the same with BURST=15 (several small pieces of ours lost together): 0.106.0 up to 516 ms and 6 waits a minute, 0.107.0 115 ms and none. Why the pieces get lost is NOT known (the Dell and probably MOKI are both on 2.4 GHz; the Dell on channel 1).
- [x] 2026-12-28: 0.106.0 put on `main` after Joe said yes (commit 51c5396). If it fails: put the 0.105.0 latest.txt (commit f5cdab0) back. include/witness.hpp (sums) and witness_net.hpp (ping over lwIP): who answers while a video stands still. Tested in tests/net_loss.cpp with a slow program, dead air (DEAD_MS) and a silent Dell (DELL_DEAD=1).
      Joe's laptop with 0.105.0: card awake, signal -37 to -50, 0 failed, still 9 waits in 1646 and 15 in 2929 pictures, nearly all "did not confirm": the dozing card was NOT the cause.
      900 pings from the Dell during a video: router 0 lost, longest 548 ms; MOKI 2 lost, longest 526. So the Dell's Wi-Fi (or the router) stalls now and then, but that explains one of the 15.
      SSH in the Console (ssh.inc talk/until) stops the desktop's round, so the Dell Browser stands still meanwhile. To be repaired. Pings typed there say nothing about a video.
- [x] 2026-12-28: 0.105.0 put on `main` after Joe said yes (commit f5cdab0). If it fails: put the 0.104.0 latest.txt (commit bfea1ed) back. include/aicset.hpp: ps_on (byte 107 of ME_CONFIG_REQ, message 151 of the recording) is 0 now; it was 1 as in Linux. LAG shows the answer to MM_GET_STA_INFO (id 118).
      Joe's laptop with 0.104.0: 9 waits over 300 ms in 1784 pictures (0.103.0: 23 in 1038), asked again 20 times. The Dell (OptiPlex 745) is on Wi-Fi, its power saving is off; ping from it to the router: 1 of 300 lost, longest 101 ms.
      That the dozing card is the cause is a GUESS until Joe has tried it. Next suspects: the card shares its radio with Bluetooth (MM_SET_COEX_REQ, message 154, bt_on=1), frames out of order (Linux puts them back in order, MOKI does not), a weak signal.
- [x] 2026-12-28: 0.104.0 put on `main` after Joe said yes (commit bfea1ed). If it fails: put the 0.103.0 latest.txt (commit 8396576) back. LAG at Joe's with 0.103.0: 20 of 23 waits were "the Dell did not confirm". include/nudge.hpp + remote.inc: tcp_rexmit when the oldest piece is unconfirmed for 4x the usual time (40 to 200 ms). aic_tx: one byte extra at multiples of 512. The cause of the loss itself is not proven; the card's confirmations (type 0x10) are still ignored.
- [x] 2026-12-28: 0.103.0 put on `main` after Joe said yes (commit 8396576). If it fails: put the 0.102.0 latest.txt (commit 2e2e783) back.
- [x] 0.103.0: TCP_TMR_INTERVAL 50 and SACK in lwipopts.h. lwIP's clock of 500 ms made MOKI wait 1 to 1.5 s before it sent a lost piece again. include/waits.hpp and lag_dell: why a video stood still.
      Joe's laptop with 0.102.0: up to 28 of 48 Wi-Fi buffers waited at once, none dropped, longest pause 9 ms, and the video still froze; YouTube at 360p hardly better.
      Measured (scripts/net_loss.py: MOKI's own network code against Linux over a TAP, pieces lost on purpose): 1 in 100 lost: 23 pictures a second and up to 1.5 s of waiting before, 31 to 33 and 0.3 to 0.5 s now. Good air: the same.
      Also measured, with moki_web.py, Xvfb, x11vnc (built from github.com/LibVNC) and Chrome with a video from the disk: x11vnc never stood still, not even on one core shared with three busy programs (9 pictures a second, longest wait 0.23 s); -xd_area 0 and -noxdamage change nothing.
      NOT known: whether pieces really get lost at Joe's; LAG will tell. NOT tried: the laptop, the real Dell, Firefox.
      test-net.sh stops at tests/net_shell.cpp (it does not know ssh.inc), since before 0.101.0; build/net-host with scripts/net_tap_test.py works by itself.
- [ ] Ideas: FAT16 and exFAT drives.

## Reusing finished programs
The .APP files on `main` are complete programs. Studio, Files and Console did not need it: ours were changed instead.
The 0.71.66 kernel file (k-0.71.66.0 to .4 joined together) still has all its names: `nm -C` and `objdump -d` show how it answered each call.
They can be used but not changed; what Joe wants changed later has to be rewritten.

## To do (what 0.71.66 has and this does not)
- [x] A small C library and window toolkit for programs of our own (0.93.0: toolkit/README.md, kernel/myprog.inc). Later: sound, an Open/Save box, more than one open at a time
- [ ] Browser: a rewrite only if Joe wants it changed
- [ ] Moki Flight: later a rewrite, needed for Level 3 (Dallas)

The network card, secure test servers and a faster clock in Bochs: NET=1, IPS=600000000 (tools/bochs/run.sh).
The mouse in Bochs moves half as far as `move` says. The test image's second account trick: ACCOUNT ADD in one run, then boot that run's data.img.
Known before this work: the Windows host test (print_room is missing) and tests/usb_bridge_test.py (its disk template is not here) do not run; `test-net.sh` does not compile since 0.66.88; `test-usb.sh` stops at tests/ahci.cpp (fat32 is not declared there, since 0.66.90); `test-book.sh` stops at tests/book_gui.cpp line 681 in 0.66.90 too.
Since 0.98.0 `test-ruth.sh` stops at the Ruth test (it does not know websearch.hpp); the lines after it do pass when run by themselves (0.100.0).
