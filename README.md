# Wolfy

Wolfy is an English-language multitool prototype for the Arduino Nesso N1.

## Navigate Wolfy 6

Wolfy starts on an animated desktop with **Menu** selected. Tap **Menu**
to choose a category, then tap a tool. Swipe up or down on the list to
move one row at a time. Tap the wolf to play or the battery to see its
readings. The clock shows UTC or `--:--` until set.

- **Keys only** — Press KEY1 briefly to cycle through Menu, Favorites,
  Wolfy and Battery. Release KEY2 after a short press to select. Repeat
  inside lists and tools. Hold KEY2 for 700 ms to return to the desktop
  with Menu selected. Releasing it there does nothing.
- **Back** — Tap the back arrow or swipe right starting at the left edge.
  This returns one level and highlights the item you opened.
- **Favorites** — Tap Favorites on the desktop, hold KEY1 for 700 ms or
  swipe down from the top of the screen. The last two shortcuts leave
  the current tool. Back from Favorites returns to the desktop. The
  initial shortcuts are Battery, Radios, Themes and System.

The first gesture after blanking only wakes the display. The default
timeout is 30 seconds, except in Level or while Focus, Motion, Games,
Themes, Update or Radio Pair has an active session.

### Find a tool

The six categories replace the seven launcher pages. These are the
default lists in **Menu**.

| Category | Items in order |
| --- | --- |
| Messages | Meshtastic, LoRa Chat, Mesh |
| Radio | Radios, Nearby, FSK, LoRaWAN |
| Control | Remote, Home, Media, Air Mouse |
| Tools | Level, Ports, Sensors, Scope, Motion, Focus |
| Play | Music, Games |
| Settings | Device setup, Battery, Wolfy, Themes, System, Library, Update, Radio Settings, Radio Pair, Developer |

**Messages** replaces the Walkie hub. For a simulation, open **Settings →
Developer**, choose **Walkie demo**, **LoRa Chat demo** or **Mesh demo**
and select **Start demo**. All three keep the radio off. Opening a tool
from Messages leaves it idle until you choose an action.

Try these paths in the offline [Wolfy Studio preview](tools/theme/index.html).
Its controls simulate device actions locally.

### Tool reference

| Tool | Hardware | How to use it |
| --- | --- | --- |
| [Remote](docs/ir.md) | IR transmitter | Switch between TV and AC in the title. Both show “No remote configured” and keep transmission disabled in the default build. |
| Level | BMI270 accelerometer | Place the board face up. Use **Zero** on a stable reference and **Reset** to clear it. |
| Battery | Fuel gauge and charger | Read charge, voltage and charging state. A dash means unavailable. |
| Wolfy | BMI270, LED and buzzer | Pet the wolf, make it howl, twist, shake or flip the board. |
| Ports | Qwiic, Grove, HAT, fuel gauge and USB | Check connected accessories and export readings. |
| Nearby | Wi-Fi or Bluetooth LE | Check battery level, locate Wolfy or broadcast a temporary name. |
| Radios | SX1262 and ESP32-C6 | Read channel power in dBm. Attach the LoRa antenna before choosing LoRa. |
| Themes | Flash, USB or Wi-Fi | Install a custom mascot, palette and tool icons or restore Evergreen. |
| System | ESP32-C6 | Inspect free heap memory, flash capacity, chip temperature, uptime, UTC time and radio status. |
| [Focus](docs/daily.md#focus) | Clock | Start a Pomodoro, countdown or stopwatch. Leaving clears the timer. |
| [Motion](docs/daily.md#motion) | BMI270 | Start a step estimate, stop to hold it or clear the count. |
| [Games](docs/daily.md#games) | BMI270 or buttons | Catch moons or repeat arrows with tilt or Left and Right. |
| [Scope](docs/lab.md#scope) | HAT | Graph 64 pairs of raw D2 and D3 readings and switch channels. |
| [Sensors](docs/lab.md#sensors) | Qwiic | Select the address of a TMP116 or TMP117 module and choose **Read**. |
| [Air Mouse](docs/hid.md) | Bluetooth LE and BMI270 | Pair with your computer, check the peer, then choose **Enable** to point and click. |
| [Media](docs/hid.md) | Bluetooth LE | Pair and enable playback and volume controls on your computer. |
| [Walkie demo](docs/walkie.md) | Memory | Send text between two simulated peers under Settings → Developer. |
| [Library](docs/library.md) | Flash and USB | Switch between two stored themes or back up and restore settings. |
| [Update](docs/update.md) | USB and flash | Verify a signed package, confirm installation on Wolfy and restart manually. |
| [Music](docs/music.md) | Buzzer | Set eight notes or rests, adjust the tempo and play once. Enable sound in Setup to hear the melody. |
| [FSK](docs/fsk.md) | SX1262 | Attach the antenna, choose a pair and side, then listen for a byte. Transmission is locked by default. |
| [Home](docs/home.md) | USB and Mac | Read a configured light and sensor through a private bridge. Switch the light and check the hub's reported state. The [Zigbee profile](docs/zigbee.md) uses an owned ZHA coordinator. |
| [LoRaWAN](docs/lorawan.md) | SX1262 and battery | Join an owner-provisioned EU868 network, then send one battery reading. Transmission is locked by default. |
| [LoRa Chat](docs/chat.md) | Memory or SX1262 | Try the local demo or exchange authenticated messages with an owned peer. Transmission is locked by default. |
| [Mesh](docs/mesh.md) | Memory or SX1262 | Send through a simulated three-node link or relay encrypted phrases between provisioned endpoints. Transmission is locked by default. |
| [Radio Settings](docs/radio-settings.md) | SX1262 and flash | Select the France EU868 profile, confirm the antenna, configure bounded presets and review shared airtime. |
| [Radio Pair](docs/pair.md) | USB and Mac | Pair two owned Chat or Mesh endpoints and optional Mesh relays. Confirm on each board or remove pairing from one board. |
| [Meshtastic](docs/meshtastic.md) | SX1262 | Listen to the public EU868 LongFast channel and send a short text on request. TX is off by default. |

The [Thread profile](docs/thread.md) extends Home to one CoAP endpoint
through an owner-configured Thread Border Router.

## Customize Favorites

Open **Menu → Settings → Device setup** or tap **Setup** in the Favorites
header. With keys, hold KEY1 to open Favorites, release it, then press
KEY1 four times and briefly press KEY2. Changes to sound, colors, idle timeout,
favorites and order save locally. “Unsaved” or “!” indicates a storage error.

- Cycle **Muted** through low, medium and high buzzer output. The companion
  sound switch mutes or restores the selected level. There is no vibration.
- Switch between **Full colors** and **Dim colors**. This adjusts the palette
  in software. The backlight only switches on or off.
- Select **Saver 15s** to shorten the idle timeout. The same tools stay
  awake during use. Themes retains its 30-second result timer.
- Select **Set UTC**, advance hours and minutes separately and choose **Set**
  or **Cancel**. The desktop shows the time. A loss of power may clear
  the clock. There is no network time synchronization.
- In **Arrange**, use **< Tool** and **Tool >** to select a tool. Move it
  within its category with **Earlier** and **Later**. Remote, Level,
  Battery and Wolfy stay fixed. To change a shortcut, cycle the numbered
  favorite in the lower left and select **Pin here**. Pinning an existing
  favorite swaps its position with the chosen slot.
- **Deep sleep** opens a confirmation with **Cancel** selected. **Sleep 60s**
  switches off the backlight and requests a timer restart. Keys and touch
  cannot wake the device early. If shutdown or a progress save is pending,
  wait and try again. Timer wake and power draw still need board testing.

### Upgrading from the paged launcher

Keep your settings or restore a [Library backup](docs/library.md). Your
saved order applies within each category. Tools always stay in their
assigned categories. An old Walkie favorite becomes **Messages** and
opens the list of messaging tools. You can also pin **Messages** in
Arrange. Developer stays last in Settings.

## Meet Wolfy

Tap the wolf on the desktop. With keys, press KEY1 twice from the startup
selection and briefly press KEY2. Tap **Pet** or **Howl**, or use KEY1 to
highlight a control and KEY2 to activate it. Hold still briefly and twist
the board in the plane of the screen to make Wolfy run. Try two shakes
from rest or turn the board face down from face up. These reactions and
the two buttons award XP and unlock badges. See [progression](docs/life.md)
for save timing, rewards and gesture thresholds. Each play action
flashes the LED. **Sound off** means muted, the initial setting. Tap it to
enable a short beep on each reaction. Sound is saved locally when toggled.
“Unsaved” means the change applies now but may be lost after a restart.

## Use the tools

Opening a tool leaves its controls idle. Tap a control or select it with
KEY1 and KEY2. Leaving or blanking stops scans, USB output and wireless
activity. “Stopping” means shutdown is being retried. Wait for it to clear
before starting another wireless session.

### Ports

- **Qwiic** probes I²C addresses, skipping known onboard devices. The first
  responding address and count of additional replies appear after the scan.
  Only connect accessories that support address probes.
- **Grove** reads IO0 and IO1 as digital inputs without enabling pulls or
  changing connector power. **HAT D2/D3** reads raw 12-bit ADC counts.
  Unconnected pins may float. The mA value is signed battery current.
- Open the board's USB CDC port in a serial monitor and toggle **USB stream**
  to export Grove, HAT and current readings once per second. “Wait” means
  the latest line could not be sent. USB CDC must be enabled.

### Nearby

Choose **Wi-Fi** to open [Wolfy Link](docs/link.md). Join **Wolfy** using
the temporary password on screen and visit `http://192.168.4.1`. Check the
live percentage or tap **Find Wolfy** for a visible alert and optional chirp.
Choose **BLE** to read the **Wolfy** Battery Service without pairing.
Disconnecting ends that BLE session. A missing reading stops either mode.
Choose [Beacon](docs/beacon.md) to advertise a temporary name without
sharing charge or accepting connections. All three modes end on **Stop**,
exit, screen blanking or after two minutes.

### Radios

With the LoRa antenna attached, choose **LoRa** for instantaneous received
signal strength at 868 MHz. Choose **802.15.4** for [2.4 GHz energy](docs/energy.md).
Start on channel 15 and use **Channel** to cycle through channels 11–26.
The graph compares the mean power of channels measured in this session.
Both measurements are receive-only. They neither decode packets
nor run a Thread or Zigbee stack. Tap **Stop** or wait up to one minute.
The 30-second idle timeout can end a session sooner.

During LoRa **Listening**, [Radio Pulse Pro](docs/pulse-pro.md) plots the
last 50 readings at four samples per second. New readings appear on the
right. Wolfy perks up when
power rises by at least 10 dB above the previous second’s average. **Limit**
sets the threshold for **HIGH**. Tap the graph to switch between session
statistics and the last three peaks in dBm, newest first. With sound enabled in
Setup, stronger readings produce higher, faster beeps at the selected volume.
Stopping or leaving clears the graph and peaks and silences the buzzer.
Tap **LoRa history** to review up to five session summaries held in memory.

If LoRa cannot start, note the message before tapping **LoRa** to retry.
**I2C** identifies a reset or power control problem. **SPI** indicates
a missing bus or radio response. **BUSY timeout** means the radio did
not become ready. Other failures name the step, such as **TCXO failed**
for oscillator setup or **RX failed** for entering receive mode.

### Themes

Choose **Settings → Themes** to see the active theme. Wolfy loads the
latest valid selection from local flash at startup, with Evergreen built in
as a fallback. No network or computer is required to use an installed theme.

1. Make a `.wfy` file with the [offline Wolfy Studio editor](tools/theme/index.html).
   See the [theme guide](themes/README.md) for the Evergreen template,
   file format and recovery instructions.
2. Select **USB** on Wolfy and choose **Send via USB** in Studio,
   or select **Wi-Fi**, join **Wolfy** using the temporary password and
   upload the file at `http://192.168.4.1`.
3. Check for **Installed** and the new name. The display stays awake for
   the session (up to two minutes). **Stop** or **Back** ends it early.
   **Reset** restores Evergreen without changing sound or other settings.

### System

Open **Settings → System** or use its default shortcut in **Favorites**.
Readings update once per second. Temperature is measured inside the chip.
A dash means unavailable. The clock reads **Unset** until the system has
a valid time.
This view works offline and never connects to a time server.

System is an example of a tool built with the [native app SDK](sdk/README.md).

### Library and Update

Open [Wolfy Studio](tools/theme/index.html) locally. Its **Device settings**
section works with **Settings → Library → USB**. A backup includes the tool
order and favorites. A restore needs **Confirm** on the device. See the
[Library guide](docs/library.md) for what gets saved and how to switch themes.

For firmware, follow the [signed update guide](docs/update.md). The **Verify
a signed firmware update** link in Studio opens the [offline verifier](tools/update/index.html).
On an authorized board with a verified backup, choose **Start USB** in
**Settings → Update**. Check the staged version and choose **Install** on Wolfy.
Power cycle manually only after “Restart to apply”.

## Host checks

From the repository root, run `make check` with GNU Make and a C++17 compiler.
This checks warnings and types before running the standalone tests, including
simulated input, animation timing, I²C failures, sensor timeouts, wireless
shutdown retries, theme transfers and recovery from interrupted writes.
Run `node --test tools/theme/*.test.js tools/update/*.test.js` for Studio
and the firmware tools (tested with Node.js 26.14.0).
Run `python3 -B -m unittest discover -s tools/pair` for the local radio
pairing tool and simulated USB peers.

## Compile for the Nesso N1

Use Arduino CLI 1.6.1 and a clean Arduino environment. Install the tested
versions from the default package and library indexes.

```sh
arduino-cli core update-index
arduino-cli lib update-index
arduino-cli core install esp32:esp32@3.3.12
arduino-cli lib install --no-deps Arduino_Nesso_N1@1.0.0 M5GFX@0.3.1 Arduino_BMI270_BMM150@1.2.4 RadioLib@7.8.1
arduino-cli compile -b esp32:esp32:arduino_nesso_n1 firmware/Wolfy
```

These commands compile without uploading. Keep tool installations, generated
binaries and private flash backups outside the repository.

## Hardware validation

The prototype has passed host checks and target compilation. Hardware behavior
is unmeasured. Before flashing, confirm the board and revision, obtain explicit
permission and verify a private backup against the original flash. The
included partition table reserves 128 KiB from the end of FFat for theme
storage at `0xfd0000`. Back up existing files separately and plan migration
to the smaller volume before changing the partition table. Never mount an
old FFat filesystem with the shortened geometry. Wolfy does not migrate or
format it.

Follow [W01–W29 in the specification](SPEC.md#6-acceptance-checks). In particular,
check all four touch corners in landscape, key timing, wake gestures and the
backlight current. Verify that face-up acceleration is positive on Z, raising
the right edge moves the bubble right and raising the bottom edge moves it
down. These mounting assumptions need a bench check. Record the tested commit,
board revision and observations in [#8](https://github.com/RomThpt/Wolfy/issues/8).
W05 still requires an agreed appliance, verified commands and a physical test
under [#9](https://github.com/RomThpt/Wolfy/issues/9).
