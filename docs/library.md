# Device library and settings

[Library](../firmware/Wolfy/LibraryApp.h) manages stored themes and
device settings offline.

## Choose a theme

Open **Menu → Settings → Library** and select **A** or **B**. Each row shows
the validated theme name or **Unavailable**. The title below the header shows the current theme.
Switch back by selecting the other row. **Reset** in Themes selects
Evergreen. Both stored themes remain selectable until another upload replaces
one. The installer uses the slot opposite the latest selection. Keep the
original files before starting an upload, which can overwrite the inactive
slot even if interrupted.

Selection writes a sequence and its bitwise inverse in the selected slot,
after the WFY1 payload. Each 12-byte entry reserves a separate four-byte
reset marker. The original install record and final reset word still work.
Startup ignores incomplete records and revalidates the selected artwork.
Each slot has space for 758 selection attempts after installation. A full
log refuses further selections of that slot until reinstallation. Switching
and resetting never erase a sector or change the partition layout.

## Move settings over USB

1. Open [Wolfy Studio](../tools/theme/index.html) locally in a Web Serial
   browser. Connect the verified board by USB and close other serial tools.
2. Open **Library** on Wolfy and choose **USB**. In Studio under **Device
   settings**, choose **Back up settings** and select the board port.
   Save the downloaded `.wfs` file. It contains sound, volume, dimming,
   power saving, favorites and tool order. Themes and companion
   progress stay separate.
3. To restore, select the file in Studio, start another **USB** session in
   Library and choose **Restore settings**. After selecting the port,
   choose **Confirm** on Wolfy to apply the validated settings. Check the
   normal settings save indicator before restarting.
4. **Cancel**, leaving the app, blanking or reaching 30 seconds discards
   any unconfirmed restore. A browser cancellation may occur after the
   transfer. Cancel on Wolfy as well. If a transfer fails, reopen **USB**
   and retry with a complete file.

Backups from the paged launcher keep their tool IDs. Wolfy 6 applies the
saved order within each [category](../README.md#find-a-tool). A restored
Walkie favorite reads **Messages** and opens the messaging list. The local
simulations are under **Settings → Developer**.

Firmware uses the [signed updater](../tools/update/index.html) linked
from Studio. See the [verification and install guide](update.md).
Library accepts no firmware and cannot authorize an update.

## Protocol and checks

Use one request per USB session at 115200 baud. Send `GET1\n` for the
49-byte file or `PUT1\n` followed by that file for a restore. The file is
ASCII `WFS1`, the 41 bytes of [Settings](../firmware/Wolfy/Settings.h) and
the little-endian IEEE CRC-32 of the preceding 45 bytes. The device checks
the installed tool count as well as ranges, uniqueness and version.
`REVIEW\n` means the file awaits a local decision. `ERR\n` indicates
rejection. The checksum detects corruption and provides no authentication.

Run `make check` and
`node --test tools/theme/theme.test.js tools/update/*.test.js`. For
[W02, W04, W08, W09 and W16–W19](../SPEC.md), verify both input paths,
held-button cancellation on entering review, timeout and wake, transfer
interruption, persistence over restart and rollback after a power cut on
authorized hardware.
