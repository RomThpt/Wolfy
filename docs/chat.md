# LoRa Chat

LoRa Chat exchanges short private messages between two owned Nesso N1
boards. It opens offline and starts no radio until **Listen** is selected.
The default build locks transmission. Only EU868 is supported.

## Local demo

1. Select **Demo**. The first side starts with a **Ready** draft.
2. Select **Send**, then **Swap**. The other side shows the received text.
3. Choose a **Phrase** or use **Prev**, **Next**, **Add** and **Del** to
   edit up to 28 printable ASCII characters. Send a reply and swap again.
4. **Stop**, Back, blanking or 60 seconds ends the demo and clears both
   inboxes. A new demo starts with a fresh temporary key.

The board's demo uses the same AES-256-GCM codec as the live pair and
keeps the radio off. Studio simulates the editor and inboxes in memory.

## Owned pair

1. Confirm the region, permitted airtime and board identity. Attach a
   suitable antenna to each board. Select France and confirm the antenna
   in [Radio Settings](radio-settings.md) before opening **Listen**. Enable
   TX there to use the separate in-session antenna control.
2. Provision each board as described below. Select **Listen** on both
   boards. Pair or radio initialization failures leave the tool idle.
3. Select **Ant?** on the sending board to confirm its antenna. Compose a
   message and select **Send**. **Sent** confirms local transmission.
   Check the other board's inbox for delivery. There are no acknowledgments
   or automatic retries. Wolfy allows one attempt per 60 seconds in this
   tool while it is running, across session starts.
4. Select **Stop** to end listening. Back, blanking, a device or storage
   error, or 60 seconds from starting also stops the session. A synchronous
   send already underway may finish before the next input poll. Other
   wireless tools remain locked during radio shutdown retries.

Both endpoints use 868.3 MHz, the same SF7–SF9 setting, 125 kHz bandwidth,
coding rate 4/5,
sync word `0x12`, eight preamble symbols and a configured power of 0 dBm.
Each 64-byte frame has a version, clear peer IDs and a clear sequence,
followed by encrypted length and text padding and a 16-byte tag.
The sender ID and sequence form the nonce, and the tag binds the entire
header and encrypted body. The receiver accepts only a higher sequence
from its configured peer, so delayed older messages are discarded.

## Private provisioning

Use the owner's trusted provisioning process to write one 56-byte NVS
blob `pair1` in the `wolfy-chat` namespace. There is no on-device pairing
UI. Provision matching records on the two boards with local and remote
IDs reversed. The IDs are distinct and nonzero. Generate a fresh random
32-byte key for each new pair.

| Offset | Bytes | Contents |
| --- | --- | --- |
| 0 | 4 | Local ID, little-endian |
| 4 | 4 | Remote ID, little-endian |
| 8 | 32 | Shared pair key |
| 40 | 8 | Last reserved transmit sequence, little-endian |
| 48 | 8 | Last accepted receive sequence, little-endian |

Set both sequences to zero only when provisioning a new key. Wolfy saves
and reads back the transmit sequence before encryption and the receive
sequence before showing text. An unexpected storage change or failure
ends the operation. Whole-flash rollback cannot be detected. If either
board loses state, provision a new key on both. Never clone or restore a
record under an existing key. Protect the board, NVS and any flash dumps.
Wolfy does not enable flash encryption or include keys in settings backups.

## Verification

Run the [host and board checks](../README.md#host-checks). The portable
chat test exercises session controls, stale records, storage errors,
packet framing and replay rules. With Mbed TLS installed on the host,
compile that test using the production cipher as well.

```sh
c++ -std=c++17 -DWOLFY_CHAT_MBEDTLS -Ifirmware/Wolfy \
  tests/chat.cpp -lmbedcrypto -o /tmp/wolfy-chat-test
/tmp/wolfy-chat-test
```

[W16 and W28](../SPEC.md) cover cancellation and demo behavior. Two-board
reception, reboot persistence, airtime and shutdown remain hardware checks
under [#8](https://github.com/RomThpt/Wolfy/issues/8).
