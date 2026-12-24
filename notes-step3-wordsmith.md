# Step 3 plan: Wordsmith out of the kernel
Finding: kernel/tuey.inc (1657 lines) needs only ~50 outside names (copystr, box, hit, filesystem, clipboard, pointer, keys,
recent list, dirty, log, b_* files). The editing engine (include/tuey.hpp) and fonts are already independent.
Method: build apps/user/wordsmith_app.cpp that includes the SAME kernel/tuey.inc through a small shim (program-side canvas
for box/text, file service calls 20-29 for files, mail events for keys/mouse), so there is one source of truth.
Stages (each delivered and checked on the laptop before the next):
 3a kernel: events carry modifiers + pointer; fonts shared read-only with programs; a slot for Wordsmith; print/clipboard calls
 3b the program draws its whole window on a canvas (host-tested with screenshots), opened as a separate test entry (built-in stays)
 3c files: Open/Save/recent through the file service
 3d clipboard with styles, printing
 3e switch the desktop icon, menu and double-click to the program; delete the kernel copy
