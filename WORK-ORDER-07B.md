# MOKI64 Work Order 07B

The 0.12.9 build adds a small cooperative task queue to the kernel. The normal
build leaves it off. On the test build, three in-memory jobs take turns at
the end of the existing desktop polling loop, after input and drawing. The
demo records its result through serial diagnostics. It neither redraws the
desktop itself nor uses filesystem or disk APIs.

## Starting build and rollback

Joe identified the supplied 0.12.8 archive as the current build to the best
of his knowledge. The archive is MOKI64-0.12.8-New-Folder(1).zip, 9,022,646
bytes, SHA-256 58428b9d0d41f5e67659b0d887e5703f32bbf722ee8acc4b42f4c090746fe2bf.
It passed ZIP validation and all 598 supplied checksum entries. The internal
version was 0.12.8-navigator. Its manifest lists source revision
`uncommitted`, Limine revision `aad3edd370955449717a334f0289dee10e2c5f01`,
GCC 14.2.0 and GNU ld 2.44. The original kernel and ISO hashes were:

- Kernel `bdbde2bd3be43113f07fb9b9529a890f49bc358386b4896bb0ef1197fd9446f3`
- ISO `2a8ff20d4823ba9dd4f866ed8d4a2d813eabc14603b1e5982cf6121ff6a4491e`

The separate read-only baseline came from that ZIP. The New Folder source
and original QEMU evidence show the path, focused blinking caret, and
pressed OK and Cancel. The original 06A report includes historical test
results, with fresh 07B evidence identified below. The packaged 07B manifests
record the build flags and artifact hashes, while SHA256SUMS identifies the
packaged source and artifacts.

Use `bash run.sh` for the packaged normal build or `bash build.sh` for a
fresh default build. `bash build.sh --task-demo` creates a separate ISO and
prints its location. It does not publish it as the default. The packaged
test build is under `build/task-demo`. To roll back, close the guest and
launch the original 0.12.8 archive in its own directory. There is no disk
format change or migration. Keep the original and your disk images backed up.

## How the queue works

| Operation | Contract |
| --- | --- |
| Initialize | Default-construct the single statically allocated kernel queue. It is noncopyable and has eight slots taking 504 bytes on x86-64. |
| Submit | Accepts a kernel-owned step function, context pointer and optional cleanup function. The caller owns context storage and keeps it valid through cleanup. Each handle consists of a slot and a 64-bit generation. |
| Pump | Rotates from the last dispatched slot and scans no more than eight slots. Runs at most one ready callback per desktop iteration. Each demo callback decrements one counter. |
| Wake | An explicit matching reason changes Waiting to Ready. The queue does not run or poll a waiting callback. |
| Cancel | Cancels a Ready or Waiting task between callbacks. The canceled flag and terminal state stay queryable. |
| Query and reap | Query exposes state, step count and wait reason or error. Retire a terminal handle using reap before reusing its slot. A slot cannot wrap its generation into a previously issued handle. |
| Errors | Invalid or stale handles, capacity exhaustion and state conflicts return status codes. Mutations during a step or cleanup return Reentrant. A step error or invalid result produces Failed. |
| Cleanup | Optional callback runs exactly once on reaching a terminal state, before a slot can be reaped. The callback must be bounded and follow the same resource rules as a step. |

| From | Legal transitions |
| --- | --- |
| Free | Ready on submit |
| Ready | Running on dispatch or Canceled on cancel |
| Running | Ready on yield, Waiting on a valid wait reason, Finished on done, Failed on error |
| Waiting | Ready on matching wake or Canceled on cancel |
| Finished, Canceled, Failed | Free on reap |

The queue counts created, completed, canceled and failed jobs, current Ready
and Waiting counts, maximum steps per pump and maximum pending jobs. Define
`MOKI_TASK_DEBUG` when compiling to enable queue invariant checks. The demo
prints one summary with nonblocking serial writes of at most one byte per
desktop iteration. A callback must voluntarily return. The queue cannot
interrupt an infinite loop, recover from arbitrary kernel faults or isolate an
application. It shares the existing kernel stack and adds no task stacks.

## Storage ownership

The existing foreground owns the controller, drive selection and both
filesystems. Boot initialization selects the ATA devices and mounts JoeFS C:
and FAT32 B:. Shell storage and wildcard commands, path and directory
commands, command history, exchange import/export handling, Navigator and
browser refresh, and file dialogs including New Folder all run synchronously
on that foreground path. C: uses the JoeFS mount and working directory.
B: uses the FAT32 exchange reader and the foreground drive-selection flag.
Both use shared ATA controller resources. Existing storage code and on-disk
formats stay intact. The scheduler is invoked only after foreground handling
returns, and its callbacks and cleanup must never enter storage, change the
mount or working directory, or take ownership of input or rendering.

A later storage service would need one executor, a bounded queue, request
data owned through completion, and atomic selection of the drive and request.
It could discard a canceled request before execution. A started write would
finish or follow the filesystem's existing error recovery before handling
cancellation. 07B adds no such service.

## Files changed

- `sched/tasks.hpp` adds the task API, table, state transitions and counters.
- `sched/desktop_demo.inc` adds the three bounded jobs and serial summary.
- `kernel/desktop.inc` adds a gated safe point after foreground work.
- `scripts/build.py` adds the opt-in build and records its flags.
- `scripts/run.py`, `VERSION`, `START HERE.txt` and `CHANGELOG.md` identify the build.
- `tests/tasks.cpp` and `scripts/task_acceptance.py` verify the host queue and
  compare the guest variants on disposable images.
- `docs/07B-VALIDATION.md` and `docs/evidence/wo07b-*` record results.
- `build/current`, `build/task-demo` and `SHA256SUMS` contain the
  build artifacts, manifests and package integrity information.

## Handoff for 07C

A separately authorized single Console window could advance its own bounded
input and rendering state from the foreground desktop loop. Keep shell
commands and disk work on that foreground path. Native application loading,
context switching, fault isolation, and shared storage requests require
separate designs and approval. 07B contains no 07C implementation.
