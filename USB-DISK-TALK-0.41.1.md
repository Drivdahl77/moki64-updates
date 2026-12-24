# 0.41.1 - USB SWITCH talks to the Wi-Fi card like Linux does
From Joe's Linux: the card (A69C:5721, "Aic MSC") is first used as a small SCSI disk ("AIC flash"), then ejected
with the standard `eject` command, and ~1 s later turns into A69C:8D81-class "AIC8800DC".
USB SWITCH now does: set configuration, pause, GET MAX LUN, INQUIRY (prints what the card says it is),
TEST UNIT READY, ALLOW MEDIUM REMOVAL, EJECT (START STOP UNIT, LoEj). If the very first command is not accepted
it resets both data channels (stop endpoint, set dequeue pointer, clear halt, bulk-only reset) and tries again.
Touchpad driver (0.41.0) is unchanged. Only the USB host test was re-run for this change.
UNVERIFIED on real hardware until Joe tests. Rollback: use the 0.41.0 folder.
