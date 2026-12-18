# Remote

Open **Menu → Control → Remote**. TV opens with Vol + focused.
Tap the title to switch between TV and AC. With keys, move past Vol + with KEY1 and press KEY2 on the title.
Changing profile sends nothing. Tap a command or briefly press KEY2 to send
once on release. Drag outside the control to cancel a tap. Hold KEY2 for
700 ms to return to the desktop. Reopening Remote restores TV.

Both profiles ship empty. **No remote configured** disables all four
commands for that profile. No IR pin setup occurs on entry, while switching
profiles or when a disabled command is pressed. The Nesso N1 has a transmit
LED only. It cannot learn codes, query the appliance or confirm its state.

## Provisioning a verified build

Use [IrProfiles.h](../firmware/Wolfy/IrProfiles.h) and rebuild as described
in the [build instructions](../README.md). Each profile has its own lock.
Leave the corresponding constant empty until an exact model, known codes
and separate hardware verification are available. Never try candidate codes.
There is no runtime import or automatic fallback.

- For a standard 38 kHz NEC TV, initialize `tvProfile` in order with the model
  name, 8-bit address, Power, Mute, Vol −, Vol + and the verification flag.
  Supply four distinct 8-bit command bytes. Zero is valid. Omit inverse bytes,
  which the encoder generates. Extended NEC and repeats are unsupported.
- For a 38 kHz AC unit, define four static `constexpr IrPulse[]` arrays from
  an external receiver or a verified reference. Each entry is one mark and
  the following space in microseconds, including a final idle space. Preserve
  the complete state, checksums and inter-section gaps of each command.
  Initialize `climateProfile` with the model, arrays for Off, Fan only,
  Cool 22 °C and Cool 24 °C in that order, then the verification flag.
  These are fixed states. If any preset is unavailable, leave AC disabled.
- Use static model strings. Check the exact model, command assignments,
  polarity, 38 kHz carrier and all four responses before setting a flag to
  `true`. Changes to captures or hardware require fresh verification. The
  build rejects incomplete or duplicate mappings marked verified. Structural
  checks cannot establish that two captures have different appliance effects.

The RMT driver uses the board's `IR_TX_PIN`, active-high marks at 33% duty
and idle low. It sends one frame synchronously, then releases the channel.
Frames must contain 2–256 pairs, marks of 1–10,000 µs, spaces of 1–32,767 µs
and at most 250 ms total. A write times out after 350 ms. **Sent** confirms
local completion only. **Send failed** may include partial output or a
teardown failure. No automatic retries occur. A channel release failure
locks further sends until restart.

## Evidence still required

`make check` uses synthetic pulses and simulated input. It checks encoding,
command order, invalid mappings, switching and cancellation. A successful
board compile does not measure optical polarity, timing, range or response.
With separate hardware authorization, record [W02–W05 and W09](../SPEC.md)
under [#8](https://github.com/RomThpt/Wolfy/issues/8). For the reference TV
in [#9](https://github.com/RomThpt/Wolfy/issues/9), record each local result
and each observed response separately at 1 m, including single volume steps.
Verify no output on entry, profile change, hold, cancelled drag or wake.
Repeat for any AC profile with the exact preset states.
