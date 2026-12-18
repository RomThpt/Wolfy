# Walkie

Open **Walkie** to choose how to send a message.

- **Meshtastic** opens the [public-channel text tool](meshtastic.md). Use it for text that
  anyone monitoring that channel may read.
- **Private Chat** opens [LoRa Chat](chat.md#owned-pair) for a pair of
  owned boards. Use [Radio Pair](pair.md) to provision the pair before listening.
- **Radio Settings** opens the [France EU868 controls](radio-settings.md)
  for region, antenna confirmation and transmission permission.
- **Local Demo** simulates boards A and B in the same device's RAM.

Each shortcut opens its destination at rest. Select the destination's
own controls when ready to start. Tap **Back** to return to Walkie or hold
KEY2 to return to the launcher. Studio simulates the screens offline.

## Try a conversation

1. Select **Local Demo**. The SX1262 stays off and messages stay in RAM. A sends to B first. Both inboxes start empty and
   the outgoing draft reads **Ready**.
2. Select **Phrase** to cycle through five drafts. **Del** removes the final
   character. Use **Prev** and **Next** to choose a letter, digit, space or
   punctuation mark. **Add** appends the chosen character.
3. Select **Send** once. **Sent locally** confirms delivery to the other
   simulated endpoint. Blank messages are rejected.
4. Select **Swap** to view the other endpoint's latest message under **In**
   and prepare a reply under **Out**. Swapping resets the outgoing draft.
5. **Stop**, Back, display loss, blanking or a 60-second deadline clears
   both inboxes and the draft.

Tap each target or use KEY1 to move the highlight and release KEY2 to
activate. Holding KEY2 returns to the launcher.

## Packet format

[WalkiePeer](../firmware/Wolfy/Walkie.h) accepts only a configured sender
and destination, both nonzero and distinct. The demo uses addresses 1 and
2. Multi-byte integers are little endian.

| Offset | Bytes | Contents |
| --- | ---: | --- |
| 0 | 3 | ASCII WK1 |
| 3 | 2 | Sender |
| 5 | 2 | Destination |
| 7 | 2 | Sequence number from 1 to 65535 |
| 9 | 1 | Text length N from 1 to 20 |
| 10 | N | Printable ASCII with at least one non-space character |
| 10 + N | 1 | CRC-8/SMBUS over the preceding bytes |

Each peer accepts only a strictly increasing sequence during one session.
A late message arriving after a newer one is discarded. Sending stops at
65535 until the session resets. No retries or automated replies occur.
The checksum detects accidental damage. Addresses and sequence numbers do
not authenticate a peer or protect messages across sessions.

## Integration and checks

The [native registry](../sdk/README.md) connects
[WalkieApp](../firmware/Wolfy/WalkieApp.h) to a local `WalkieDevice`.
Starting the demo requires radio status Off. The normal idle timeout
applies. Holding Stop across the deadline cannot restart the demo.

Run `make check`. The [host test](../tests/walkie.cpp) exercises both
directions, bounded input, wrong peers, corruption, stale packets, sequence
exhaustion, UI geometry and repeated teardown. The following compile
must fail with the transmission lock message.

```sh
c++ -std=c++17 -Ifirmware/Wolfy -DWOLFY_WALKIE_TX=1 -fsyntax-only tests/walkie.cpp
```

The shortcut checks also exercise reordered launcher slots, key and touch
input and release after wake. Physical buttons, touch and RF behavior remain
board checks under [#8](https://github.com/RomThpt/Wolfy/issues/8).
