# 0.31.0: drive C on the Lenovo's own drive

MOKI 64 can now use a **partition named MOKI64** on the Lenovo's SATA drive as its drive C. Files,
settings and your command history are then kept between boots.

## How it stays safe

- MOKI 64 only claims a partition whose GPT name is exactly **MOKI64** (capital letters don't matter)
  and which is at least 128 MiB. If there isn't one, it behaves as before and writes nothing.
- It only ever uses the **first 128 MiB** of that partition (JoeFS 64's current size).
- Every single write command is checked, in the driver itself, against that window. A write anywhere else
  (your Linux partition, the boot partition, the partition table) is refused before it reaches the drive.
  The test tries all of those on purpose, and a deliberately broken guard makes the test fail.
- DISKINFO and PARTITIONS open the drive in a mode that cannot write at all.
- A partition that holds anything other than zeros or a JoeFS 64 filesystem will not be formatted
  (FORMAT refuses a disk that is not blank), so an accident cannot wipe real data.

## Step 1: make room (do this once, with GParted)

**Before you start:** copy anything you can't lose off the Linux side. Resizing a partition is normally safe, but
it is the one step here that moves your Linux data around. Plug the laptop into the wall so it
can't die halfway. Don't switch it off while GParted is working.

1. On any computer, download **GParted Live** (the `amd64` ISO) from gparted.org/download.php.
2. Write it to a USB stick the same way you wrote the MOKI 64 image (Disks, then Restore Disk Image). A second
   stick is best. If you only have one, you can use the MOKI stick and write the MOKI image back afterwards.
3. Boot the Lenovo from that stick. In the GParted menu press Enter for the defaults; accept the keyboard
   and language prompts, and choose `0` for the normal graphical screen.
4. Top right, make sure the drive shown is the 1 TB Seagate (usually `/dev/sda`, about 931 GiB).
5. Right-click the big Linux partition (`/dev/sda2`, about 930 GiB) and choose **Resize/Move**.
   Set **Free space following (MiB)** to `8192` and press **Resize/Move**. (8 GiB is plenty: MOKI 64 uses
   128 MiB today.)
6. Right-click the grey **unallocated** space and choose **New**. Set:
   - **File system:** `cleared`  (this fills it with zeros, which MOKI 64 wants)
   - **Partition name:** `MOKI64`  (exactly this)
   - leave "Create as" on Primary Partition and everything else as it is. Press **Add**.
7. Press the green check mark (Apply All Operations) and confirm. The shrink can take a while on a
   spinning disk (anywhere from a few minutes to an hour). Wait until it says everything succeeded.
8. Close GParted, choose Exit, shut down, remove the stick.
9. **Start Linux normally once** to confirm it still boots and your files are there. If it doesn't, tell me
   before doing anything else.

## Step 2: use it from MOKI 64

1. Boot the 0.31.0 image.
2. The Console should say: `STORAGE: C: IS THE "MOKI64" PARTITION ON ST1000LM035-1RK172...`, followed by a
   line saying there is no file system yet and the disk is left unchanged. That is expected.
3. Type `FORMAT YES`, then `YES` when asked. This checks that the 128 MiB is all zeros, then creates the
   file system. It reads 128 MiB from a spinning disk, so give it up to a minute.
4. Try `DIR`, `MD TEST`, `WRITE HELLO.TXT "hello"`, then `SHUTDOWN`.
5. Boot MOKI 64 again and type `DIR` and `TYPE HELLO.TXT`. If the file is still there, drive C works.

## If something goes wrong

- MOKI 64 says it has no MOKI64 partition: tell me what `PARTITIONS` shows. The name or size is probably wrong.
- FORMAT says "DISK IS NOT BLANK": the partition was not created as `cleared`. Tell me; don't force it.
- Anything on the Linux side misbehaves: stop and tell me. Nothing in MOKI 64 writes outside the partition,
  so the cause would be the resize.
- To go back to 0.30.2: `bash rollback-to-0.30.2.sh`. (The MOKI64 partition can stay; older versions ignore it.)

## For the record

`kernel/ahci.inc`: `Session` has a write window, `run()` allows only IDENTIFY, READ DMA EXT,
WRITE DMA EXT and FLUSH CACHE EXT and refuses writes outside the window, `ahci_storage_init()` claims
the partition, `ahci_device()` presents it to JoeFS 64. `kernel/storage_shell.inc` picks the IDE disk
(emulator) or the SATA partition for drive C. `tests/ahci.cpp` now has 65 checks, including a full
JoeFS 64 format/write/flush/remount on the simulated drive and every out-of-window write the guard must
refuse.
