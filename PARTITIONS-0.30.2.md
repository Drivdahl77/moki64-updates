# 0.30.2: PARTITIONS, stage 3 of the storage driver

## What it does

New Console command **PARTITIONS** (or **PARTS**). For each SATA drive it:

1. asks who the drive is (same as DISKINFO),
2. reads the first few sectors of the drive, where the partition table lives,
3. shows what is there: for each partition its kind (Windows, Linux, EFI system and so on), where it
   starts, how big it is, and its name.

It understands both modern GPT tables and old MBR tables, and it checks the tables' built-in checksums,
so if one is damaged it says so instead of guessing.

## Safety

- It only **reads**. The only drive commands in the whole driver are IDENTIFY (describe yourself) and
  READ. There is no write command anywhere in this file, and the test checks that the drive never
  receives one and that the "write" flag is never set.
- It reads at most a few dozen sectors at the very start of the drive: the partition table, not your
  files.
- Every wait has a time limit; the controller's port is stopped again afterwards.

## What to do

1. Boot the 0.30.2 image on the Lenovo.
2. Type PARTITIONS.
3. Send me a photo. (If DISKINFO from 0.30.1 worked, this should too.)

## Why it matters

This shows me exactly what is on the Lenovo's drive: Windows, Linux, or an empty space. The next step,
using part of the drive as MOKI 64's own drive C, needs that picture, and the rule stays: MOKI 64 will
only ever use a partition you pick, after asking, and will never touch the others.

## For the record

New `include/partitions.hpp` (table reader, host-tested: 25 checks in `tests/partitions.cpp`);
`kernel/ahci.inc` now keeps the port open for several commands (`Session`, `run`) and adds
`cmd_partitions`; `tests/ahci.cpp` grew a simulated GPT/MBR disk (29 checks). Roll back with
`bash rollback-to-0.30.1.sh`.
