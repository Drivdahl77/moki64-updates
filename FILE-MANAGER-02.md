# MOKIE64 0.12.3 — GUI Work Order 02

Based on the supplied MOKIE64 0.12.2 Console Mouse source.

- Files shows yellow folder icons and separate program, document, and generic file icons.
- Right-click a row for its actions. Right-click empty space for Refresh. Use Escape or click outside to dismiss the menu. Arrow keys and Enter also work in the menu.
- Properties shows the full path, type, attributes, exact file size, and valid timestamps when stored. Folder totals count immediate files and immediate subfolders and sum the bytes of immediate files. Use the arrow or Page Up/Page Down keys to scroll long dialogs. Click Close or press Escape to return.
- On C:, Rename stays in the current folder, and Copy creates a file with a new name in that folder. Existing destinations are protected. Delete requires the Delete button or Y. Files use JoeFS UNDELETE retention. Only empty folders can be removed, and folder removal is permanent.
- B: stays read-only. Its mutation actions are disabled. FAT32 dates are shown as stored local time at two-second resolution. JoeFS timestamps are unavailable. FAT32 folder totals are unavailable when a directory is unreadable or exceeds the 256-sector Properties scan limit.

## Deferred features

Open navigates folders and shows file details for files. Launching files in applications, graphical New Folder, folder copying, recursive totals and cross-folder or cross-drive GUI copies are deferred. The existing console commands remain available.

## Verification

- Built the desktop and console-recovery ISOs with the release compiler flags.
- Ran in QEMU using disposable disk images. Verified both drives, folder and file Properties, four icon classes, nested navigation, double-click, and menu dismissal. Confirmed that browsing and Properties left the C: image byte-identical.
- Copied and renamed a C: file, canceled deletion, then confirmed deletion. Restored the file through console UNDELETE and verified its contents.
- Ran the existing Files regression for long names, nested and empty folders, scroll navigation, Refresh, and boot without B:. Checked console HELP and wheel scrolling.
- Ran the JoeFS host recovery suite and mounted the bundled FAT32 image with the FAT32 host test. Lenovo hardware and timing were not measured.
