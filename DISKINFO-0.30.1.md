# 0.30.1: DISKINFO, stage 2 of the storage driver

Your DISKS photo showed one SATA controller (AMD, AHCI mode on) with a SATA drive on port 0 and an
optical drive on port 1. No NVMe. So the Lenovo's internal drive is a SATA drive, and that is what this
step talks to.

## What DISKINFO does

For each SATA drive, it sends the drive **one** command: ATA IDENTIFY DEVICE, which means "describe
yourself". It prints the model, firmware version, size and whether it is solid-state or spinning.

- It does **not** read anything you stored on the drive (no files, no Windows, no Linux data).
- It cannot write: the command it sends is read-only by nature, and the test checks that the "write"
  flag is never set and that exactly one command is sent.
- The optical drive on port 1 is not touched at all.
- Every wait has a time limit. If the drive is busy or silent, DISKINFO says so and gives up.
- It stops the controller's port when finished, so it is left tidy.

## What to do

1. Boot the 0.30.1 image on the Lenovo.
2. In the Console type: DISKINFO
3. Send me a photo of the screen.

## What comes next

Stage 3 (0.30.2): read sectors, so MOKI 64 can show the partition table already on the drive (what
Windows or Linux put there). Still read-only.
Stage 4: use a drive or partition you choose as MOKI 64's drive C. It will ask first and never touch
anything else.

## For the record

New `kernel/ahci.inc`; new host test `tests/ahci.cpp` (18 checks, run by test-usb.sh) with a simulated
AHCI port. As always, a simulation proves the logic, not that the real chip agrees; that is what your
photo will tell us. Roll back with `bash rollback-to-0.30.0.sh`.
