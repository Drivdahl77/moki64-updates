# 0.30.0: DISKS, stage 1 of the storage driver

## What it is

A new Console command, **DISKS**. It finds the computer's storage controllers (the chips that talk to
the internal drive) and tells you what each one reports. It is a **look only**: it reads a few status
registers on the controller and never reads from or writes to any drive. Nothing on your computer can
change because of it.

## What it shows

- Each storage controller: its place on the PCI bus, its maker and model numbers, and its type
  (SATA/AHCI, NVMe, RAID, old-style IDE and so on).
- For SATA (AHCI): how many ports it has, and for each port whether a SATA drive, an optical drive or
  nothing is attached.
- For NVMe: its version, whether it reports ready, and its queue limits.

## What to do

1. Boot the 0.30.0 image on the Lenovo.
2. In the Console type: DISKS
3. Photograph the screen (or type out what it says) and send it to me.

If it says a controller is in RAID mode or "not in AHCI mode", that is a firmware setting. Do not change
it yet; tell me and we will decide together.

## What comes next

Stage 2 (0.30.1): ask the drive who it is (IDENTIFY: model name and size). Still read-only.
Stage 3: read sectors, so MOKI 64 can see the partitions already on the drive.
Stage 4: write to a MOKI 64 drive. This will only ever touch a drive or partition you choose, and I will
make it ask first.

## For the record

New `kernel/disks.inc`; new host test `tests/disks.cpp` (12 checks, run by test-usb.sh). Roll back with
`bash rollback-to-0.29.3.sh`.
