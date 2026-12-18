# Wolfy

**Product specification · Draft 0.6 · 18 December 2026**

Wolfy is a pocket multitool for the Arduino Nesso N1. The design takes
inspiration from the Flipper Zero's small, self-contained tools. The goal is
to take Wolfy out of a pocket, choose a tool and use it with one hand.

The name, target board, multitool concept, interactive wolf, animated
desktop, six menu categories and custom themes are confirmed.
The first release described below is a proposal for discussion. An English prototype has
passed host tests and compiled for the Nesso N1. See the [build instructions](README.md).
Remote ships with both appliance profiles empty and cannot transmit by default. Physical validation
and appliance testing are pending.

## 1. First release

The prototype starts offline on the stock board without an account or
an existing network connection. Some optional tools need an accessory
or computer. The proposed release outcomes are listed below.

| Tool | What the user wants to do | What success looks like |
| --- | --- | --- |
| Remote | Change the volume on a familiar TV | One button press produces one volume step on the selected TV |
| Level | Check whether a shelf is level | A bubble and two angles show the direction and size of the tilt |
| Battery | Decide whether to plug Wolfy in | The screen shows charge, voltage and charging state |
| Wolfy | Play with the companion | Tap or twist to trigger animation and feedback |
| Ports | Check an accessory | Read digital levels, ADC counts or I²C responses and export readings locally |
| Nearby | Check battery level or locate Wolfy | Read charge, trigger a local alert or observe a temporary BLE name |
| Radios | Measure channel energy | Compare received power by channel and review LoRa session summaries |
| Themes | Personalize Wolfy | Install a mascot, tool icons and palette locally and restore Evergreen on request |
| System | Check device status offline | Read memory, flash capacity, chip temperature, uptime, UTC time and radio status |
| Focus | Time a task | Start, pause and reset a work interval, countdown or stopwatch |
| Motion | Estimate steps | Count acceleration peaks during an explicit session and show missing readings |
| Games | Play a short round | Catch four moons or repeat four arrows by tilting or selecting buttons |
| Scope | Compare two HAT channels | Graph recent ADC counts and show gaps for missing samples |
| Sensors | Read a Qwiic temperature module | Check identity before showing a fresh TMP116 or TMP117 reading |
| Air Mouse | Move a computer pointer | Pair, enable and use rotation and click controls |
| Media | Control a media player | Pair, enable and send playback or volume commands |
| Walkie demo | Try messaging offline | Send text between two simulated peers in memory with the radio off |
| Library | Manage themes and settings | Select a valid slot or back up and restore settings over USB |
| Update | Install a signed build | Stage a newer version over USB and select it for boot only with local approval |
| Music | Compose an eight-beat melody | Edit notes and rests, set a tempo and follow playback even when muted |
| FSK | Read a byte from an owned peer | Receive a matching GFSK frame and ignore duplicates during the session |
| Home | Check a light and sensor | Read an owner-configured hub over USB and verify the light state after On or Off |
| LoRaWAN | Share battery status with a private network | Join by OTAA, then request one battery uplink on port 10 |
| LoRa Chat | Message a second owned board | Exchange authenticated short text over a provisioned link or try a local demo |
| Mesh | Relay a message between owned boards | Demonstrate a three-node hop in memory or forward encrypted phrases through authorized relays |
| Radio Settings | Configure live packet radios in France | Choose Off or France, set bounded presets, confirm antenna, authorize TX and view airtime |
| Radio Pair | Pair owned Chat and Mesh boards | Generate fresh keys locally over USB, confirm on each board and remove the local pairing on request |
| Meshtastic | Exchange public text with a nearby Meshtastic radio | Receive and explicitly send broadcast text on EU868 LongFast |

Remote is the proposed headline tool. It needs one known appliance and a
verified set of infrared commands. If no appliance is available, the first
hardware demonstration can use Level and Battery while Remote remains unverified.

## 2. Hardware boundaries

| Built into the Nesso N1 | Design consequence |
| --- | --- |
| 135 × 240 color touchscreen and two programmable keys | Use landscape mode at 240 × 135 and support both touch and physical controls |
| Infrared transmitter | Send known commands. Learning from another remote requires an external receiver |
| BMI270 accelerometer and gyroscope | Measure tilt, recognize motion, estimate steps and drive pointer movement |
| Rechargeable 250 mAh battery and fuel gauge | Read the gauge and measure runtime on a real device |
| ESP32-C6, 16 MB flash, Wi-Fi, Bluetooth LE and a separate LoRa radio | Store settings locally. Start wireless features only on request, one at a time |
| Grove, Qwiic and expansion pins | Support input readings and address probes. NFC and 125 kHz RFID each require suitable external hardware |

Hardware references include the [Arduino Nesso N1 user manual](https://docs.arduino.cc/tutorials/nesso-n1/user-manual/)
and [board datasheet](https://docs.arduino.cc/resources/datasheets/TPX00227-datasheet.pdf).

## 3. Interaction design

Wolfy 6 replaces the paged launcher with an animated desktop. Start with
**Menu** selected. Show the themed wolf against a lakeside landscape, UTC
(`--:--` when unset) and battery status. Indicate unreadable charge with
a question mark. During wireless shutdown retries, show **Stopping** in
place of the gauge. Keep all touch targets inside 240 × 135 pixels.

Open the [six categories](README.md#find-a-tool) in this order.

| Category | Default contents |
| --- | --- |
| Messages | Meshtastic, LoRa Chat, Mesh |
| Radio | Radios, Nearby, FSK, LoRaWAN |
| Control | Remote, Home, Media, Air Mouse |
| Tools | Level, Ports, Sensors, Scope, Motion, Focus |
| Play | Music, Games |
| Settings | Device setup, Battery, Wolfy, Themes, System, Library, Update, Radio Settings, Radio Pair, Developer |

Show up to three rows. Mark the selection with a highlight and a chevron.
Center it where possible and show the scroll position for longer lists.

| Input | Result |
| --- | --- |
| Tap a target or release KEY2 after a short press | Open the tapped or highlighted item, or activate its control |
| Press KEY1 briefly | Cycle through Menu, Favorites, Wolfy and Battery on the desktop. Elsewhere, cycle through rows or controls |
| Tap the wolf or battery on the desktop | Open the companion or Battery directly |
| Start below the list header and swipe up or down at least 32 pixels | Move to the next or previous row without wrapping or opening it |
| Tap Back or swipe right at least 60 pixels starting in the leftmost 16 pixels | Return one level with the previous selection highlighted. Stay put on the desktop |
| Hold KEY1 for 700 ms or swipe down at least 45 pixels from the top 32 pixels | Exit the current tool and open Favorites. Back from Favorites returns to the desktop |
| Hold KEY2 for 700 ms | Return to the desktop with Menu highlighted. Consume the release |

Resolve swipes on release. Reject swipes that drift more than 24 pixels
across the intended axis or reverse more than 12 pixels after a drag.
Cancel a tap permanently if the finger leaves its target or travels more
than 24 pixels from the starting point on either axis, even if it returns.
Continue checking the separate swipe thresholds until release. Cancel
overlapping inputs and abandon a touch on a failed read. Opening a tool
never activates a command. Consume held input across screen changes
until release.

Keep all tools and controls reachable with two keys if touch fails.
Use text or a shape alongside color to indicate status. Start with English
interface labels for the prototype, subject to the language decision below.

## 4. Tool behavior

### Favorites and setup

Start with Battery, Radios, Themes and System as four distinct favorites.
The fifth target, **Setup**, also opens from **Settings → Device setup**.
In Arrange, swap neighboring movable tools within the same category.
Keep Remote, Level, Battery, Wolfy, Device setup and Developer fixed.
Use the existing registration IDs and apply saved order separately to
each category. Preserve earlier backups and favorites. A pinned Walkie
ID opens **Messages** and carries that label in Favorites and Arrange.
Keep all three demos under **Settings → Developer**.

Persist favorites and order together with volume, mute, color dimming and
saver mode. Keep unreadable settings intact and indicate unsaved changes.

Set UTC hours and minutes offline with explicit confirmation. Show the
clock on the desktop when known. Do not persist a stale time of day.
Provide three buzzer duty levels and mute. Use software dimming because
the backlight is binary. No vibration control is available.

### Companion

The confirmed prototype behavior is as follows.

- On the desktop and in the companion view, Wolfy blinks and dozes after
  12 seconds without a reaction or screen change. Waking the display starts
  a brief wake animation. A charging or pre-charge reading takes priority
  over the tired pose at 15% or less. Unknown charge never means empty.
- **Pet** makes Wolfy happy. **Howl** shows a howling pose. The companion
  uses the gyroscope to detect a twist from rest and make Wolfy run. The two
  explicit actions remain available when “No gyro” indicates missing data.
  Read acceleration alongside rotation for shake and flip reactions.
  Show [mood, level, XP and badges](docs/life.md). Award a tool bonus
  for successful Level zeroing and a theme bonus on installation.
- A reaction requests a 180 ms LED flash and, if enabled, an 80 ms beep.
  **Sound off** and **Sound on** show the current setting. Start muted when
  no setting can be read. Save locally on explicit changes. Indicate
  a failed save with “Unsaved”.
- Leaving the view or blanking stops feedback and motion sensing.
  Animations and twists do not extend the backlight timeout.

### Remote

Show the appliance name above four controls arranged in a two-by-two grid.
The proposed commands are **Power**, **Mute**, **Vol −** and **Vol +**.
Highlight **Vol +** initially to keep Power away from the default action.

- The prototype adds a [profile selector](docs/ir.md) in the title, accessible
  by touch or after Vol + in keyboard order. Start on TV each time Remote opens.
  Switching profiles clears feedback and never sends a command.
- Support one standard NEC TV and one air conditioner with four captured
  presets. The proposed AC controls are Off, Fan only, Cool 22 C and Cool 24 C.
  Each profile requires separate verification of the exact model and all
  four commands before enabling transmission.
- Send one logical command per completed action. Holding a control does not
  repeat it. Show brief local feedback after transmission.
- Wolfy has no infrared acknowledgement channel. The display can say
  “Sent” but cannot claim the appliance changed state.
- If no profile is configured, show “No remote configured” and disable sending.
  Never cycle through candidate codes.

### Level

Place Wolfy face up on a stable surface. Show a moving bubble, a center
target and signed tilt angles for the horizontal and vertical screen axes.
Use the center target to indicate when both angles are within 1° of zero.
This is a display threshold. Measurement accuracy still needs bench testing.

- **Zero** takes a stable reference reading and marks the display “Relative”.
- **Reset** returns to the original reference. Leaving Level does the same.
- While the device moves, show “Hold still” and reject calibration.
  If the sensor is unavailable, hide the bubble and show “Sensor unavailable”.

### Battery

Display whole-percent charge, voltage in volts to two decimal places and
the charging state reported by the board. Refresh once per second while open.
Show a dash for any unavailable value. A failed read must never appear as
an empty battery. USB connection alone does not establish charging status.

### Ports

The prototype checks one Qwiic address per poll from 0x08 through 0x77,
excluding known internal addresses. Report the first response and additional
count, no responses or a bus error. Read Grove digital inputs and HAT D2/D3
raw ADC counts on request. Show signed gauge current in mA. The USB CDC
toggle exports these pin and current readings once per second. Indicate
missing data and stalled output. Never use UART as a fallback.

### Nearby

Share only battery percentage through the BLE Battery Service or the
[Wolfy Link](docs/link.md) page on a single-client local Wi-Fi access point.
Keep a fresh password and session token in RAM. Poll every two seconds.
Accept only Find from the page, at most once per two seconds. Show a short
alert and respect sound and volume settings. Stop sharing on invalid charge
or BLE client disconnection. [Beacon](docs/beacon.md) separately advertises
a temporary BLE name without connections or charge data. End each mode on
Stop, exit, blanking, mode change or after two minutes.

### Radios

Show instantaneous received power at 868 MHz with the LoRa receiver or
802.15.4 energy detection on [channels 11–26](docs/energy.md). Each
802.15.4 session starts on channel 15. Sample only the selected channel,
show its live reading and statistics, and chart the mean dBm for each
measured channel. While waiting for a fresh reading after switching,
show a dash. Discard all channel measurements at session end.
Prompt for the LoRa antenna before activation. Sample at 250 ms intervals
for up to one minute.
Show LoRa power, bus, readiness or command failures in place of dBm.
Only report signal strength after confirming receive mode.
Both modes are receive-only. Neither records packets or identifiers.
The Nesso N1 runs neither a Thread nor a Zigbee stack.

During LoRa reception, [Radio Pulse Pro](docs/pulse-pro.md) shows
**Listening**, live dBm, the last 50 readings and session minimum, mean
and maximum. **HIGH** indicates a reading at or above the user limit
(default −80 dBm, adjustable from −120 to −40 dBm in 5 dB steps).
Keep five session summaries in RAM. Tapping the live graph switches
between statistics and the three most recent peaks, newest first. A peak
starts at 10 dB above the preceding four readings’ mean. Update its maximum until the
rise falls to 5 dB or less. Highlight new highs and raise the themed
wolf’s ears for 500 ms. Map −120 to −40 dBm linearly to graph height and,
when sound is enabled, 35 ms beeps from 800 to 2800 Hz at intervals
decreasing from 1000 to 200 ms. Clamp that mapping at both ends and keep
the live reading in dBm. Use the saved volume. Silence the buzzer and
discard the trace and peaks on stop, mode change, failure, exit, blanking
or timeout, including during shutdown retries.

### Themes

The confirmed prototype uses [Wolfy Theme v1](themes/README.md). Show the
active name on entry. Only an explicit USB or Wi-Fi action starts a transfer.
Show the selected mode and connection instructions. Stop on exit, display
loss, user cancellation or a two-minute deadline. Report the result and
discard incomplete or invalid uploads. Once saved, a theme survives a lost
confirmation. **Reset** restores Evergreen across restarts.

Apply the palette to every on-device screen and use the selected animation
frames on the desktop and companion. Show the eight original tool icons
in their menu rows. Load the newest valid selection offline. If no
selection can be read, use Evergreen. Keep the two 64 KiB theme slots
outside FFat and block uploads on unknown data.

### System

The [native app SDK](sdk/README.md) registers System at compile time. Show
free heap and total flash in KiB, chip temperature in Celsius, uptime, UTC
time and wireless activity. Sample once per second while visible. Use a
dash for missing temperature or flash and “Unset” for an uninitialized
clock. Never request network access for diagnostics.

### Other native tools

The following behaviors describe the integrated prototype. Sensor tuning,
radio compatibility and power use still need hardware checks.

- [Focus, Motion and Games](docs/daily.md) run in the foreground. Stop on
  exit. Emit one companion outcome for completed work, a countdown or a
  finished round. Discard stale accelerometer input after 100 ms.
- [Scope and Sensors](docs/lab.md) sample only on request. Keep 64 HAT
  pairs in RAM. Probe the selected temperature module without querying the
  onboard charger address. Clear the last reading on failure.
- [Air Mouse and Media](docs/hid.md) require Pair and a separate Enable
  after the peer appears. Stop on idle blanking, link loss, exit or the
  two-minute limit. Stop pointing if fresh gyro data stops for 250 ms.
- **Messages** replaces the Walkie hub. Open each messaging tool idle.
  Keep Radio Settings and Radio Pair in Settings. Under Developer, show
  **Walkie demo**, **LoRa Chat demo** and **Mesh demo**. Require **Start
  demo** for each simulation and return to Developer on Back. Keep radios
  off. [Walkie](docs/walkie.md) simulates two peers and clears their
  inboxes on Stop, exit, blanking or after 60 seconds.
- [Library](docs/library.md) selects one of two validated theme slots.
  Export settings or review a restore over USB for up to 30 seconds.
  Applying a restore requires a fresh confirmation on the device.
- [Update](docs/update.md) accepts signed packages for newer releases.
  Stage in the inactive application slot within two minutes. After
  verification, allow 30 seconds to select Install. Restart manually.
- [Music](docs/music.md) keeps eight notes or rests and a tempo of
  60–180 BPM in RAM. Play once at the saved volume, showing each beat
  even when muted. Stop on request, exit, blanking or buzzer failure.
  Keep the draft until restart. Studio simulates the beats silently.
- [FSK](docs/fsk.md) listens for one-byte values from an owned peer for
  up to 60 seconds. Stop on exit, blanking or device failure. Require a
  France profile, confirmed antenna and separate transmission opt-in
  before any send. Leave transmission locked by default.
- [Home](docs/home.md) uses a private bridge on the owner's Mac. Require
  a fresh lamp reading for On or Off, then show the state reported by the
  hub. Expire readings in ten seconds. Cancel, Back, blanking or six
  seconds without a reply ends the wait. Keep credentials off the board.
  The [Zigbee profile](docs/zigbee.md) checks that the light and sensor
  belong to the configured ZHA coordinator and come from paired devices.
  Recheck before each write. Pairing and permit-join stay under the owner's
  control in Home Assistant.
- [LoRaWAN](docs/lorawan.md) requires separate antenna confirmation, Join
  and Send actions. Lock all transmission without the France profile, current transmission permission and
  private provisioning. Reserve a fresh DevNonce durably before joining.
  Send a valid battery percentage only on request. End the session after
  one uplink, on cancel, exit, blanking, failure or after 60 seconds.
- The [Thread profile](docs/thread.md) uses Home over USB. Route a single
  configured CoAP resource through the owner's Thread Border Router and
  check the endpoint's reported state after On or Off. Require a matching
  Mac IPv6 route, interface and gateway before each request. Failed
  routing or endpoint exchanges leave the write controls disabled.
- [LoRa Chat](docs/chat.md) uses AES-256-GCM with an owner-provisioned pair
  key, authenticated peer IDs and persistent sequence checks. A local demo
  exchanges text with the radio off. Live transmission requires the France profile, current transmission
  permission and a separate antenna confirmation. Stop on request, exit,
  blanking, failure or after 60 seconds.
- [Mesh](docs/mesh.md) demonstrates three-node delivery in memory. Live
  operation requires private endpoint and relay provisioning and current
  France transmission permission. Confirm the antenna, then select Start or Relay. Bind
  each forwarding envelope to its packet and remaining hop count with
  a Mesh key, and protect the message with the endpoint pair key. Persist
  sequence checks and forward through up to two relays. Limit the session
  to 60 seconds from antenna confirmation and stop on request, exit,
  blanking or failure.
- [Radio Settings](docs/radio-settings.md) defaults to Off and saves region
  and bounded presets. Antenna and TX consent expire at reboot. All SX1262
  packet attempts share a 36-second rolling-hour budget, with a durable
  reservation before TX and conservative aging after reset.
- [Radio Pair](docs/pair.md) provisions two endpoints and up to two Mesh
  relays over owner-controlled USB. Each board reviews its role and
  requires local confirmation. Apply only after all boards confirm.
  Generate new credentials for the entire group with each run. Keep
  keys out of displays, logs and settings backups. Remove local Chat
  and Mesh credentials only after on-board confirmation.
- [Meshtastic](docs/meshtastic.md) uses the stock public LongFast channel
  on 869.525 MHz. Start listening only on request with France and antenna
  confirmed. Require the shared transmit opt-in and airtime budget for
  each explicit send. Keep the latest incoming text and a 32-character
  outgoing draft in memory. Transmit broadcast text with zero hops.
  Clear the inbox and draft on stop, exit, blanking, failure or after
  60 seconds. Studio simulates the session locally.

## 5. Power and firmware design

Switch off the backlight after 30 seconds without input. Saver shortens
that interval to 15 seconds outside Themes. Keep it on while
Level is open, Focus is running, Motion is tracking, a game is underway
or Themes or Update has an active transfer or installation review. Keep it
on during a Radio Pair USB session. Start a fresh idle interval on
completion, always 30 seconds for Themes. The first
touch or key press after blanking wakes the screen and consumes the entire
gesture. Measure current draw with the display on and off before setting a
runtime target. Never enter deep sleep on idle. Require a second action
with Cancel selected by default and a working 60-second wake timer. Block
sleep on outstanding shutdown, save or backlight failure. Consume inputs
held across timer restart.

The prototype uses C++ with the Arduino ESP32 board package and Arduino_Nesso_N1.
Keep input handling, rendering and device access separate
so navigation can be tested without a board.

- A shared input handler turns touch and key events into actions. The
  shell owns navigation, inactivity timing and wake behavior.
- Each tool owns its screen state and releases its resources on exit.
  A missing peripheral should disable only the affected feature.
- Require an initialized display and a completed action before starting
  a scan, transfer, pairing or other interactive session. Stop them on exit or blanking. Retry failed radio shutdowns
  even while blank and block new wireless sessions until shutdown succeeds.
- Keep the remote profiles in firmware and calibration in memory.
  Keep temporary Wi-Fi passwords out of storage. Paired HID hosts can
  retain BLE bonds across restarts.

## 6. Acceptance checks

These are proposed release criteria. All physical results are pending.
[Issue #8](https://github.com/RomThpt/Wolfy/issues/8) tracks the board checks.
[Issue #9](https://github.com/RomThpt/Wolfy/issues/9) tracks the transmitter,
verified profile and W05. Record the board revision, firmware version and
observed results when testing.

| ID | Test | Expected result |
| --- | --- | --- |
| W01 | Start on battery with USB disconnected | Animated desktop accepts input within 3 seconds of power-on. Menu is highlighted |
| W02 | Open every tool in all six categories using keys only, then touch only. Try the wolf and battery shortcuts | Both paths reach each idle screen. Back restores the parent selection. Holding KEY2 returns to the desktop with Menu highlighted |
| W03 | Open Control → Remote, hold KEY2 for 700 ms and release | Desktop stays visible. No IR command is sent and Menu stays closed |
| W04 | Let the display blank, then tap Power | The screen wakes and the appliance stays unchanged |
| W05 | Exercise each command on the agreed appliance from 1 m away | Each action produces the expected response exactly once |
| W06 | Zero Level, tilt each axis independently, then return to the reference | The correct axis responds and the bubble returns to the center target |
| W07 | Disconnect and reconnect USB while Battery is open | Values refresh without freezing or inventing a charge state |
| W08 | Simulate unavailable touch, IMU and gauge readings separately | Keys still work, missing data is explicit and other tools remain usable |
| W09 | Run 50 open and close cycles across the six categories. Scroll long lists, swipe back from the left edge and cancel drags | No reset, stuck input, accidental selection or IR transmission. Focus and scroll position match each route |
| W10 | Open Wolfy with each input path, pet, howl, twist from rest, toggle sound and restart | Reactions animate and flash the LED. A fresh setup is silent. The beep follows the saved setting |
| W11 | Observe idle, low charge, charging, blanking and wake. Wake by touching Sound | Wolfy dozes, appears tired at 15% or less and reacts to charging. The display blanks at 30 seconds. Wake leaves sound unchanged |
| W12 | Probe Qwiic with no accessory and a known compatible device. Read known Grove and HAT inputs | Internal addresses are skipped. The external address, digital levels and raw ADC counts match the fixture |
| W13 | Toggle USB stream with a serial monitor, disconnect and reconnect, then exit | Grove, HAT and signed mA appear once per second. Unavailable output shows “Wait”. Export stops on exit |
| W14 | Check Link, BLE and Beacon on a phone. Try Find with sound on and off. Keep the display awake | Only charge is shared over Link and BLE. Find shows a message and respects mute. Beacon shows the temporary name only. Switch, BLE disconnect and timeout end the relevant mode |
| W15 | Attach the LoRa antenna. Try LoRa muted and with sound, vary received power, then switch to 802.15.4 and keep the display awake | At 868 MHz, verify live dBm, the rolling graph, peaks, ears and pitch, rate and volume. Check HIGH and history. Cycle channels 11–26 and verify independent means and silent readings. No transmission. Listening stops within one minute |
| W16 | Open each session-based tool, cancel input, start activity, blank and wake. Simulate a failed radio stop | Entry, cancellation and wake start nothing. Blanking stops activity. Shutdown retries block new wireless sessions |
| W17 | Install distinct themes over USB and temporary Wi-Fi, then reboot offline | Both modes show instructions and report success. The chosen wolf animates on the desktop and companion. The original eight tool rows retain their icons and all screens use the palette |
| W18 | Interrupt an upload, reject a damaged file, simulate unavailable storage and reset a valid installation | Keep the previous valid selection on failed transfer. Fall back to Evergreen if nothing loads. Reset survives reboot |
| W19 | Leave Themes idle during transfer, hold Stop through completion and switch to Nearby or Radios after exit | Stay awake for up to two minutes, then show the result for 30 seconds. No restart on release. No overlapping radio activity |
| W20 | Open Favorites by tap, header swipe and KEY1 hold. Try interrupted swipes, wake and Back. Open System offline | Cancellation, release and wake activate no shortcut. Back from System restores the favorite. System shows available values and marks an unset clock |
| W21 | Reorder tools within a category, swap favorites, set UTC and adjust volume, colors and saver. Restart offline | Group membership, order and preferences persist. The desktop shows UTC when set. Saver blanks eligible screens at 15 seconds as defined in section 5 |
| W22 | Cancel deep sleep, retry with shutdown pending, then confirm when ready | Only the final confirmation sleeps. Restart after 60 seconds consumes held inputs |
| W23 | Shake, flip, zero Level and install a theme. Wait for save and restart offline | Each accepted event earns its reward once. XP and badges persist |
| W24 | Finish work, a break and a game while holding a control | One reward per successful outcome, none for a break. Release starts nothing |
| W25 | Track steps and play by tilt, then interrupt readings | No stale steps or moves. Games still accept buttons. Exit stops sampling |
| W26 | Compare Scope with Ports, disconnect a temperature sensor and blank the screen | Trace gaps and failed readings are explicit. Acquisition stops on blanking |
| W27 | Pair with an authorized host, enable each HID tool and interrupt the link. Try Nearby during shutdown | No input before Enable. Check pointer orientation, click release and media response. No overlapping radio activity |
| W28 | Start all three demos under Settings → Developer. Swap peers in Walkie and LoRa Chat, send via the Mesh relay and restart. Separately check the Meshtastic wire fixture | Demos deliver locally with radios off and restart with an empty inbox and Ready draft. Back returns to Developer. The public wire fixture matches and the Meshtastic draft resets |
| W29 | Switch slots, restore a paged backup with a Walkie favorite and reordered tools, then stage a signed newer build. Cancel each USB review before repeating with confirmation | Cancellations preserve preferences and boot selection. Confirmed changes survive restart. Walkie opens Messages, order stays within categories and held input cannot confirm |

Before any firmware replacement, confirm the connected board, obtain
permission to flash, save a private backup of the current flash contents
and verify the backup against the device. Keep device backups outside version
control. A generic Espressif USB identifier alone cannot identify the board.

## 7. Decisions for the next revision

1. **Main use case** — Should Remote lead the first release, or is another
   tool the main reason to carry Wolfy?
2. **Target appliance** — If Remote stays in scope, which brand and exact
   model will serve as the reference for W05?
3. **Interface language** — Should the device show English, French or both?
4. **Configuration** — Is a built-in profile enough, or should users be able
   to update profiles over USB without recompiling?

Later candidates include a dashboard for personal Bluetooth sensors and device-specific Qwiic drivers.
Choose the next tool after testing the first release on battery power.
