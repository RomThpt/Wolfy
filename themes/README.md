# Wolfy Theme v1

A theme replaces the mascot, tool icons and display colors. The device reads
a fixed-size data file with no code, fonts, URLs or scripts.

## Make your own theme

Open [Wolfy Studio](../tools/theme/index.html) directly in a modern browser.
Evergreen opens immediately. No server, network or package install is needed.

1. Give the theme a name. To start from another theme, choose its folder,
   or use **Select files** for a .wfy file or the three source files below.
2. Select a frame or icon, then a palette swatch. Draw with **Pencil**,
   **Erase**, **Fill** or **Pick**. With the canvas focused, use the arrows
   to move and Space to apply the tool. Undo and redo cover the last 40 edits.
   Import or export a single tile as a native-size PNG.
3. Choose an animation. Assign each of its four steps a frame number, or
   click a step to edit the shared frame. Play advances every 300 ms.
   Try the [desktop and menus](../README.md#navigate-wolfy-6) by tapping
   the preview or using Next, Select and Back. Hold KEY1 for Favorites
   or KEY2 for the desktop. Check the wolf on the desktop and the
   eight original icons in their tool rows.
   The simulation uses packed pixels, approximate fonts and sample readings.
   Preview buttons cannot control hardware or start a transfer.
4. Choose a palette entry and change its color. The editor preserves pixel
   indices. Fix contrast warnings or empty tiles before saving or sending.
   **Reset palette** restores the colors from when the theme was opened.
5. **Save to library** stores the packed theme in this browser under its name.
   File storage can depend on browser settings and the folder location.
   **Back up** downloads all saved themes. **Restore** validates the entire
   backup before asking to replace the saved library. Unsaved edits are
   excluded. Keep a separate copy before clearing browser data or moving Studio.
6. **Download .wfy** exports the current theme for installation or later editing.
   The original source files stay unchanged.

### Install

Open **Menu → Settings → Themes**. Tap a control or cycle with KEY1 and
short-press KEY2 to select USB, Wi-Fi or Reset. Wait for any previous
wireless session to finish stopping. Each installer stays awake for up to
two minutes. Tap **Stop** to cancel. Tap **Back** or hold KEY2 for 700 ms
to leave.

- **Wi-Fi** — Open the Wi-Fi installer in Themes on Wolfy. Join the temporary
  network using the details shown on the device. Open the displayed address
  in your browser and choose the downloaded `.wfy` there. The device page
  handles the upload locally (`POST /theme` with the raw file body).
- **USB** — Use a data cable and close any serial monitor. Open the USB
  installer on Wolfy. In Studio, choose **Send via USB** and select
  the port for the Nesso N1 you identified. If Web Serial is unavailable,
  try desktop Chrome or Edge, or use Wi-Fi. On a timeout or interrupted
  transfer, reopen the installer and send the whole file again.

**Installed** confirms that Wolfy validated and saved the file. Check the
active name on the device if the computer loses the connection before
confirmation. All on-device screens change immediately. The Nearby battery
page uses the active colors. The browser installer keeps its own fixed
colors so it remains readable during recovery.

### Device library

Open **Menu → Settings → Library**. Select **A** or **B** to switch between validated
installed themes. Back up or restore device settings in Studio over USB.
See the [device library guide](../docs/library.md) for rollback and local
confirmation. Studio also links to the [signed updater](../tools/update/index.html).

### Recovery

- **Timed out** or **Upload failed** leaves the previous selection in use.
  Reopen a transfer and resend the complete file. **Stop failed** means
  shutdown is being retried. Wait for **Stopping** to clear.
- **Reset** selects the built-in Evergreen theme across restarts. It does
  not erase the theme slots or reset other settings. If **Reset failed**
  appears, check the active name and retry.
- At startup Wolfy loads the newest valid selection from two 64 KiB slots,
  falling back to the older valid selection or Evergreen. Missing storage
  leaves Evergreen available. **Unavailable** can indicate a missing or
  unwritable partition, disabled USB CDC or a Wi-Fi startup failure.
- The [partition table](../firmware/Wolfy/partitions.csv) shortens FFat by
  128 KiB to reserve `0xfd0000` through `0xfeffff`. Before changing layouts,
  verify a private flash backup and plan migration of existing FFat files.
  Never reuse the old volume with the smaller size. Unknown data or an
  incomplete ownership stamp leaves that slot read-only and blocks both
  installers. Reset still works on a valid owned slot. Preserve the data
  and recover the partition separately after verifying its contents.

## Source folder

Keep the three files together at the top level, using the exact names below.

### theme.json

```json
{
  "version": 1,
  "name": "Evergreen",
  "colors": {
    "background": "#061711", "panel": "#0D271F", "selected": "#143A2D",
    "accent": "#69F5A9", "text": "#EDFFF2", "muted": "#9BBEAC",
    "line": "#36765B", "success": "#A8EA72",
    "ink1": "#07100E", "ink2": "#20533F", "ink3": "#468E73",
    "ink4": "#51C887", "ink5": "#BEF8DC", "ink6": "#FFD278",
    "ink7": "#FF957E"
  },
  "animations": {
    "Idle": [0, 0, 1, 0], "Blink": [0, 3, 3, 0],
    "Happy": [5, 5, 0, 1], "Howl": [6, 7, 7, 6],
    "Doze": [10, 11, 11, 10], "Charging": [4, 4, 6, 4],
    "Tired": [3, 8, 9, 8], "Wake": [9, 4, 2, 0],
    "Run": [12, 13, 14, 15]
  }
}
```

- The name has 1–23 printable ASCII characters (32–126), including at
  least one non-space character.
- All 15 colors use `#RRGGBB`. The example gives their on-disk order,
  numbered 1–15. JSON keys can appear in any order. Each animation has
  exactly four integer frame numbers from 0 to 15. Repeat a number to
  hold a pose.
- Drop the low 3 red, 2 green and 3 blue bits to obtain RGB565. For the
  contrast check, restore the discarded bits as zeros. Compute brightness
  as `floor((299R + 587G + 114B) / 1000)` on those channels. Each of text,
  accent and muted must differ in brightness by at least 55 from each of
  background, panel and selected. On the device, success indicators use
  accent when success differs by less than 55 from background or panel.

### sprites.png and icons.png

- **sprites.png** is 320 × 320 pixels. Arrange sixteen 80 × 80 frames in
  four rows of four. Number them left to right, then top to bottom.
- **icons.png** is 128 × 16 pixels. Arrange eight 16 × 16 icons in one row
  in this order — Remote, Level, Battery, Companion, Ports, Nearby, Radio, Themes.

Use sRGB with hard transparency for predictable results. Alpha zero maps to
index 0. Other pixels become opaque and take the closest source palette
entry by squared RGB distance, with ties going to the lowest index.
Each frame and icon needs at least one visible pixel.

## Binary layout

The file is exactly 52,324 bytes. Offsets below are inclusive and multibyte
numbers use little-endian order.

| Byte range | Contents |
| --- | --- |
| 0–3 | ASCII `WFY1` |
| 4–27 | Name, padded with zero bytes through byte 27 |
| 28–57 | 15 RGB565 values in the color order above |
| 58–93 | Nine four-byte animation sequences in the order above |
| 94–95 | Two zero bytes |
| 96–51,295 | Sixteen complete frames of 3,200 bytes each |
| 51,296–52,319 | Eight complete icons of 128 bytes each |
| 52,320–52,323 | IEEE CRC-32 of bytes 0–52,319 |

Store each tile in row-major order. Each byte packs two indices, left
pixel in the high nibble. CRC-32 uses reflected polynomial `0xedb88320`,
initial value `0xffffffff` and final XOR `0xffffffff`.

USB runs at 115200 baud. Send ASCII `WFY1\n`, wait for `READY\n`, then send
204 blocks of 256 bytes, waiting for `NEXT\n` after each. Send the last
100 bytes and wait for `OK\n`. Stop on `ERR\n`, an unexpected reply or
five seconds without completing an exchange. Each `\n` is one LF byte.

## Checks

From the repository root, run `node --test tools/theme/*.test.js`
with Node 20 or newer. This exercises editing, library backups, navigation,
the codec and simulated USB. Regenerate the offline Evergreen bundle after
source changes with `node tools/theme/bundle.js`. To compare a browser export of the
unchanged Evergreen folder against the built-in artwork, compile
`tests/theme.cpp` as a C++17 host test with `-Ifirmware/Wolfy` and pass the
path to the downloaded file as its only argument. Hardware checks remain
separate.
