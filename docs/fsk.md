# FSK

Attach the Nesso N1 antenna before listening. Use two owned devices with
the same **Pair** (1–16) and opposite roles (**A > B** and **B > A**).
Change pair and role while stopped. **Listen** starts the SX1262 only
on demand. The default firmware can receive and always shows **TX locked**.
Opening the tool starts no radio. Studio displays a simulated byte of 42.

**In** shows the last accepted byte. **Byte +** increments **Out**, wrapping
from 255 to 0. **Stop**, Back, display loss, idle blanking, a receiver error
or the 60-second limit clears both bytes and antenna confirmation. Radio
shutdown retries continue while hidden and block other wireless sessions.
If startup fails, check the board, antenna and shared bus before retrying.

## Transmission controls

The default [policy](../firmware/Wolfy/Fsk.h) has no region, board approval
or transmit permission. Keep it unchanged in shipping builds. Any separate
transmit build requires an explicit EU868 profile, board verification and
transmit approval. Verify the channel, power, antenna, airtime and local
requirements for the actual deployment before enabling it. This profile
does not determine whether transmission is permitted at a location.

Only in an approved build, confirm the antenna is attached with **Ant?**
after starting each session. Check **Ant OK** before pressing **Send**.
One release requests one transmission. No automatic replies or retries
occur. Attempts are spaced at least 60 seconds apart during a boot, even
across sessions or after failure. **Sent** indicates local completion.
It does not confirm delivery. Stop and inspect the device after an error.

## Interoperability

Use [RadioLib 7.8.1](../README.md#compile-for-the-nesso-n1). The profile
uses 868.3 MHz, 50 kb/s GFSK, BT 0.5, 25 kHz deviation, 156.2 kHz RX
bandwidth, a 32-bit preamble, sync bytes `57 46 53 4B`, NRZ and RadioLib's
two-byte modem CRC. Configured output power is 0 dBm. The fixed ten-byte
payload is laid out as follows.

| Offset | Value |
| --- | --- |
| 0–2 | `57 46 01` for magic and version |
| 3 | Pair number |
| 4–5 | Sender then receiver, 1 for A and 2 for B |
| 6–7 | Nonzero little-endian sequence number |
| 8 | Data byte |
| 9 | CRC-8/SMBUS over bytes 0–8 |

Each receiver accepts increasing sequence numbers from the selected peer
for one session. Restart listening after a peer reboot. Pair numbers and
checksums provide no authentication or privacy. Use only non-sensitive
values. Walkie remains a separate local simulation with its LoRa lock intact.

## Verification

Run [host checks and a board compile](../README.md#host-checks).
Fake peers exercise framing, wrong pairs, duplicates, cancellation, timeout,
unavailable hardware, transmit gates and failed shutdown. Studio has no RF
access. Under [#8](https://github.com/RomThpt/Wolfy/issues/8), separately
verify [W15, W16 and W28](../SPEC.md), SPI sharing with the display, TCXO
startup, antenna switching and receive behavior on the intended board.
Actual range, power and packet delivery remain unmeasured.
