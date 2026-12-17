# Wolfy

**Product specification · Draft 0.2 · 17 December 2026**

Wolfy is a pocket multitool for the Arduino Nesso N1. The design takes
inspiration from the Flipper Zero's small, self-contained tools. The goal is
to take Wolfy out of a pocket, choose a tool and use it with one hand.

The name, target board, multitool concept and interactive wolf are confirmed. The first release
described below is a proposal for discussion. An English prototype has
passed host tests and compiled for the Nesso N1. See the [build instructions](README.md).
Remote has no appliance profile and cannot transmit. Physical validation
and appliance testing are pending.

## 1. First release

The proposed first release runs on the stock board, away from a computer,
without an account or a network connection. It should answer three questions.

| Tool | What the user wants to do | What success looks like |
| --- | --- | --- |
| Remote | Change the volume on a familiar TV | One button press produces one volume step on the selected TV |
| Level | Check whether a shelf is level | A bubble and two angles show the direction and size of the tilt |
| Battery | Decide whether to plug Wolfy in | The screen shows charge, voltage and charging state |

Remote is the proposed headline tool. It needs one known appliance and a
verified set of infrared commands. If no appliance is available, the first
hardware demonstration can use Level and Battery while Remote remains unverified.

## 2. Hardware boundaries

| Built into the Nesso N1 | Design consequence |
| --- | --- |
| 135 × 240 color touchscreen and two programmable keys | Use landscape mode at 240 × 135 and support both touch and physical controls |
| Infrared transmitter | Send known commands. Learning from another remote requires an external receiver |
| BMI270 accelerometer and gyroscope | Measure stationary tilt and detect twists on the companion screen |
| Rechargeable 250 mAh battery and fuel gauge | Read the gauge and measure runtime on a real device |
| ESP32-C6, 16 MB flash, Wi-Fi, Bluetooth LE and a separate LoRa radio | Store settings locally. Leave wireless features inactive in the proposed first release |
| Grove, Qwiic and expansion pins | Allow future accessories. NFC and 125 kHz RFID each require suitable external hardware |

Hardware references include the [Arduino Nesso N1 user manual](https://docs.arduino.cc/tutorials/nesso-n1/user-manual/)
and [board datasheet](https://docs.arduino.cc/resources/datasheets/TPX00227-datasheet.pdf).

## 3. Interaction design

The confirmed launcher starts with Remote highlighted. The WOLFY wordmark
and battery status sit above a divider. An animated wolf appears to the
left of three labeled tools. The Evergreen theme uses mint highlights,
ivory text and a dark pine background. An outline marks the selection.

Tap the wolf or highlight Wolfy after Battery to open the companion.
The input rules below also apply to this view.

| Input | Launcher | Inside a tool |
| --- | --- | --- |
| Tap a labeled target | Open the tool | Activate that control |
| Tap the back arrow | No action | Return to the launcher |
| Press KEY1 | Cycle through Remote, Level, Battery and Wolfy | Move to the next control, if any |
| Release KEY2 after a short press | Open the highlighted tool | Activate the highlighted control |
| Hold KEY2 for 700 ms | Stay on the launcher | Return to the launcher and consume the release |

Keep the last tool highlighted when returning home. Opening a tool never
activates a command. A touch must start and end on the same target. Moving
off a target cancels the tap. Ignore a held input across screen changes until
it is released.

Every action must remain accessible with the two keys if touch fails.
Use text or a shape alongside color to indicate status. Start with English
interface labels for the prototype, subject to the language decision below.

## 4. Tool behavior

### Companion

The confirmed prototype behavior is as follows.

- On the launcher and in the companion view, Wolfy blinks and dozes after
  12 seconds without a reaction or screen change. Waking the display starts
  a brief wake animation. A charging or pre-charge reading takes priority
  over the tired pose at 15% or less. Unknown charge never means empty.
- **Pet** makes Wolfy happy. **Howl** shows a howling pose. Only the companion
  view reads the gyroscope. A twist from rest makes Wolfy run. The two
  explicit actions remain available when “No gyro” indicates missing data.
- A reaction requests a 180 ms LED flash and, if enabled, an 80 ms beep.
  **Sound off** and **Sound on** show the current setting. Start muted when
  no setting can be read. Save locally only on an explicit toggle. Indicate
  a failed save with “Unsaved”.
- Leaving the view or blanking stops feedback and motion sensing.
  Animations and twists do not extend the backlight timeout.

### Remote

Show the appliance name above four controls arranged in a two-by-two grid.
The proposed commands are **Power**, **Mute**, **Vol −** and **Vol +**.
Highlight **Vol +** initially to keep Power away from the default action.

- Use one built-in profile containing a model identifier, protocol, address
  and command values verified for that appliance.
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

## 5. Power and firmware design

After 30 seconds without input, switch off the backlight. Keep it on while
Level is active so the reading stays visible during measurement. The first
touch or key press after blanking wakes the screen and consumes the entire
gesture. Measure current draw with the display on and off before setting a
runtime target or choosing a deeper sleep mode.

The prototype uses C++ with the Arduino ESP32 board package and Arduino_Nesso_N1.
Keep input handling, rendering and device access separate
so navigation can be tested without a board.

- A shared input handler turns touch and key events into actions. The
  launcher owns navigation, inactivity timing and wake behavior.
- Each tool owns its screen state and releases its resources on exit.
  A missing peripheral should disable only the affected feature.
- Keep the initial remote profile in firmware and calibration in memory.
  The first release needs no filesystem, saved credentials or activity log.

## 6. Acceptance checks

These are proposed release criteria. All physical results are pending.
[Issue #8](https://github.com/RomThpt/Wolfy/issues/8) tracks the board checks.
[Issue #9](https://github.com/RomThpt/Wolfy/issues/9) tracks the transmitter,
verified profile and W05. Record the board revision, firmware version and
observed results when testing.

| ID | Test | Expected result |
| --- | --- | --- |
| W01 | Start on battery with USB disconnected | Launcher accepts input within 3 seconds of power-on |
| W02 | Open and exit every tool using keys only, then touch only | Both paths work and the previous selection is preserved |
| W03 | Hold KEY2 inside Remote, then release it | Launcher appears and no IR command is sent |
| W04 | Let the display blank, then tap Power | The screen wakes and the appliance stays unchanged |
| W05 | Exercise each command on the agreed appliance from 1 m away | Each action produces the expected response exactly once |
| W06 | Zero Level, tilt each axis independently, then return to the reference | The correct axis responds and the bubble returns to the center target |
| W07 | Disconnect and reconnect USB while Battery is open | Values refresh without freezing or inventing a charge state |
| W08 | Simulate unavailable touch, IMU and gauge readings separately | Keys still work, missing data is explicit and other tools remain usable |
| W09 | Run 50 open and close cycles across all three tools and Wolfy | No reset, stuck input or unintended IR transmission occurs |
| W10 | Open Wolfy with each input path, pet, howl, twist from rest, toggle sound and restart | Reactions animate and flash the LED. A fresh setup is silent. The beep follows the saved setting |
| W11 | Observe idle, low charge, charging, blanking and wake. Wake by touching Sound | Wolfy dozes, appears tired at 15% or less and reacts to charging. The display blanks at 30 seconds. Wake leaves sound unchanged |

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

Later candidates include a LoRa messenger between two owned boards, a
dashboard for personal Bluetooth sensors and a Qwiic accessory tester.
Choose the next tool after testing the first release on battery power.
