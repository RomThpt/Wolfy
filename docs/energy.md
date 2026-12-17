# 2.4 GHz energy

Open **Radios** and choose **802.15.4**. The Nesso N1 uses its built-in
ESP32-C6 radio. No extra module, network credentials or pairing are needed.
This measures received power only. It never requests frames, identifies
senders or transmits. Energy alone cannot distinguish wireless protocols.

- Start on channel 15. Tap **Channel** to advance through channels 11–26,
  wrapping from 26 to 11. With the keys, move from **Stop** to **Channel**
  with KEY1 and release KEY2 to advance. Only the selected channel is sampled.
- The latest reading appears in dBm. After changing channels, a dash
  replaces the live reading until the next sample. Readings are about
  250 ms apart. Changing channels does not reset the one-minute deadline.
- The 16 graph positions correspond to channels 11 through 26 from left to
  right. The bright underline marks the selection. Each bar shows the
  channel’s mean, scaled from −120 to −40 dBm. An empty position has no
  samples. Min, Mean and Max cover all readings for the selected channel
  in this session. Mean is the arithmetic average in dBm rounded to the
  nearest whole number, with ties away from zero.
- If [LoRa summaries](pulse-pro.md) are available, tap the panel to cycle
  through them and back. The top line still shows the live 2.4 GHz channel
  and power. The LoRa limit and buzzer do not apply to 802.15.4.
- **Stop**, switching to LoRa, leaving, display blanking, failure or
  timeout clears all channel readings. Attach the LoRa antenna before
  switching to LoRa. A new 802.15.4 session starts on channel 15.

A failed start, channel selection or reading ends the session and shows a
diagnostic. Wait for any shutdown retries to finish before starting again.

## Verification

Wolfy Studio uses synthetic values and its local preview clock. Use Play
or Step to advance the simulation. The preview has no access to the board
or the surrounding radio environment.

Run `make check` and the [project checks](../README.md#host-checks). For
[W15 and W16](../SPEC.md), verify channel changes, sample timing, accuracy
against known levels, physical controls and shutdown on a confirmed Nesso
N1. Hardware evidence remains under [issue #8](https://github.com/RomThpt/Wolfy/issues/8).
