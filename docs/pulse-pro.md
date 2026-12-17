# Radio Pulse Pro

Open **Radios** and attach the LoRa antenna before choosing **LoRa**.
The Nesso N1 uses its SX1262 receiver to measure power at 868 MHz. Opening
the screen, changing the threshold or reviewing a summary starts no radio.
Measurements are receive-only. They cannot identify a device or decode a
packet.

## Live readings

Tap a control or use KEY1 to cycle through LoRa, 802.15.4, the limit and
the large panel. Release KEY2 to activate the selection.

- **Limit** starts at −80 dBm. Each press raises it by 5 dB. After −40 dBm
  it wraps to −120 dBm. **HIGH** appears while the latest LoRa reading
  meets or exceeds the limit, including when muted. For example, −75 dBm
  triggers a −80 dBm limit and −85 dBm clears it.
- **Min**, **Mean** and **Max** cover every valid reading since the start,
  even after older readings leave the 50-sample graph. Mean is the
  arithmetic average of the displayed dBm values, rounded to the nearest
  whole dBm with ties away from zero.
- Tap the large panel to switch between statistics and the three newest
  **Peaks**. Wolfy still raises its ears on a rise of at least 10 dB over
  the previous four readings. Changing the limit leaves this relative
  detector and the strength-based sound unchanged.

## Session history

**Stop**, switching receivers, leaving, blanking, a receiver failure or
the one-minute timeout ends the session. Sound, graph and peaks clear.
The last five LoRa sessions with at least one valid reading keep their
sample count, minimum, mean and maximum in RAM. An interrupted session
includes only successful readings. The limit and summaries reset on reboot.

Tap **LoRa history** to see the newest summary. Tap again to see older
sessions and cycle back to the main view. Reviewing a summary never resumes
sampling. During 802.15.4 reception the top line continues to show live
channel power and the summary is labeled LoRa.

## Verification

A missing or unresponsive receiver shows a [diagnostic](../README.md#radios)
in place of live readings. Host tests use synthetic power values and fake
device responses. They cannot establish receiver accuracy, antenna
performance, audible feedback or display readability. Run `make check`
and verify [W11, W15 and W16](../SPEC.md) on a confirmed Nesso N1 under
[issue #8](https://github.com/RomThpt/Wolfy/issues/8). Check threshold
crossings with sound muted and enabled, then stop and compare the latest
summary with the final readings. Verify that wake and held releases never
restart a stopped session.
