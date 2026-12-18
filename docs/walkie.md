# Walkie

To try two simulated boards on one Wolfy, open **Menu → Settings →
Developer → Walkie demo**. The other Developer rows open the
[LoRa Chat demo](chat.md#local-demo) and [Mesh demo](mesh.md#try-the-demo).
Each waits for **Start demo** and keeps the radio off.

For live messaging, open **Menu → Messages**. An old Walkie favorite
now opens this list. Pick [Meshtastic](meshtastic.md) for public text,
[LoRa Chat](chat.md#owned-pair) for two owned boards or [Mesh](mesh.md)
for a relay. [Radio Settings](radio-settings.md) and [Radio Pair](pair.md)
are in **Menu → Settings**. Selecting a tool starts no radio session.

## Try a conversation

1. In Walkie demo, choose **Start demo**. A sends to B first. Both
   inboxes start empty and the outgoing draft reads **Ready**.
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
activate. Tap Back or swipe right from the left edge to return to
Developer. Hold KEY2 for 700 ms to return to the desktop.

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

The [navigation checks](../tests/navigation.cpp) exercise menu routes,
key and touch input and release after wake. Physical buttons, touch and RF
behavior remain board checks under [#8](https://github.com/RomThpt/Wolfy/issues/8).
